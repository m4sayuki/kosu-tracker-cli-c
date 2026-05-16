#include "report.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>

/* ------------------------------------------------------------------ */
/* Date parsing                                                         */
/* ------------------------------------------------------------------ */

int parse_date(const char *value, char *date_str, size_t size) {
    if (!value || !date_str || size == 0) return -1;

    time_t now = time(NULL);
    struct tm tm_local;
    localtime_r(&now, &tm_local);

    if (strcmp(value, "today") == 0) {
        strftime(date_str, size, "%Y-%m-%d", &tm_local);
        return 0;
    }
    if (strcmp(value, "yesterday") == 0) {
        time_t yesterday = now - 86400;
        struct tm tm_y;
        localtime_r(&yesterday, &tm_y);
        strftime(date_str, size, "%Y-%m-%d", &tm_y);
        return 0;
    }
    /* Validate YYYY-MM-DD */
    if (strlen(value) == 10 &&
        isdigit((unsigned char)value[0]) &&
        isdigit((unsigned char)value[1]) &&
        isdigit((unsigned char)value[2]) &&
        isdigit((unsigned char)value[3]) &&
        value[4] == '-' &&
        isdigit((unsigned char)value[5]) &&
        isdigit((unsigned char)value[6]) &&
        value[7] == '-' &&
        isdigit((unsigned char)value[8]) &&
        isdigit((unsigned char)value[9])) {
        snprintf(date_str, size, "%s", value);
        return 0;
    }
    return -1;
}

/* ------------------------------------------------------------------ */
/* Minimal JSON field extractor                                         */
/* ------------------------------------------------------------------ */

/*
 * Search for "key":"value" or "key":null in a JSON line.
 * Fills buf with the value (empty string if null).
 * Returns 1 if key found, 0 otherwise.
 */
static int json_get_string(const char *line, const char *key,
                            char *buf, size_t size) {
    if (!buf || size == 0) return 0;
    buf[0] = '\0';

    /* Build search pattern: "key": */
    char pattern[256];
    snprintf(pattern, sizeof(pattern), "\"%s\":", key);

    const char *p = strstr(line, pattern);
    if (!p) return 0;

    p += strlen(pattern);
    /* Skip whitespace */
    while (*p == ' ' || *p == '\t') p++;

    if (strncmp(p, "null", 4) == 0) {
        buf[0] = '\0';
        return 1;
    }
    if (*p != '"') return 0;
    p++; /* skip opening quote */

    size_t i = 0;
    while (*p && i < size - 1) {
        if (*p == '\\') {
            p++;
            if (!*p) break;
            if (*p == '"')       { buf[i++] = '"'; }
            else if (*p == '\\') { buf[i++] = '\\'; }
            else if (*p == 'n')  { buf[i++] = '\n'; }
            else if (*p == 'r')  { buf[i++] = '\r'; }
            else if (*p == 't')  { buf[i++] = '\t'; }
            else                 { buf[i++] = *p; }
            p++;
        } else if (*p == '"') {
            break;
        } else {
            buf[i++] = *p++;
        }
    }
    buf[i] = '\0';
    return 1;
}

/* ------------------------------------------------------------------ */
/* Dynamic array for aggregation                                        */
/* ------------------------------------------------------------------ */

typedef struct {
    char name[512];
    int  count; /* number of samples */
} Entry;

typedef struct {
    Entry  *entries;
    size_t  len;
    size_t  cap;
} EntryArray;

static void ea_init(EntryArray *ea) {
    ea->entries = NULL;
    ea->len = 0;
    ea->cap = 0;
}

static void ea_free(EntryArray *ea) {
    free(ea->entries);
    ea->entries = NULL;
    ea->len = 0;
    ea->cap = 0;
}

static void ea_add(EntryArray *ea, const char *name) {
    if (!name || name[0] == '\0') return;
    /* Search existing */
    for (size_t i = 0; i < ea->len; i++) {
        if (strcmp(ea->entries[i].name, name) == 0) {
            ea->entries[i].count++;
            return;
        }
    }
    /* New entry */
    if (ea->len >= ea->cap) {
        size_t new_cap = (ea->cap == 0) ? 16 : ea->cap * 2;
        Entry *new_entries = realloc(ea->entries, new_cap * sizeof(Entry));
        if (!new_entries) {
            fprintf(stderr, "kosu: out of memory\n");
            exit(1);
        }
        ea->entries = new_entries;
        ea->cap = new_cap;
    }
    snprintf(ea->entries[ea->len].name, sizeof(ea->entries[ea->len].name),
             "%s", name);
    ea->entries[ea->len].count = 1;
    ea->len++;
}

static int entry_cmp(const void *a, const void *b) {
    const Entry *ea = (const Entry *)a;
    const Entry *eb = (const Entry *)b;
    return eb->count - ea->count; /* descending */
}

static void ea_sort(EntryArray *ea) {
    if (ea->len > 1) {
        qsort(ea->entries, ea->len, sizeof(Entry), entry_cmp);
    }
}

/* ------------------------------------------------------------------ */
/* JSON output helpers                                                  */
/* ------------------------------------------------------------------ */

static void print_entry_array_json(const EntryArray *ea, int interval_minutes) {
    printf("  [\n");
    for (size_t i = 0; i < ea->len; i++) {
        char esc[1024];
        json_escape(ea->entries[i].name, esc, sizeof(esc));
        int minutes = ea->entries[i].count * interval_minutes;
        printf("    {\"name\": \"%s\", \"samples\": %d, \"minutes\": %d}",
               esc, ea->entries[i].count, minutes);
        if (i + 1 < ea->len) printf(",");
        printf("\n");
    }
    printf("  ]");
}

/* ------------------------------------------------------------------ */
/* OpenAI API call                                                      */
/* ------------------------------------------------------------------ */

/*
 * Build prompt text containing summary data, call curl, extract output_text.
 */
static void call_openai_ai(const char *date_str, const char *model,
                            int total_samples, int total_minutes,
                            const EntryArray *by_app,
                            const EntryArray *by_cat,
                            int interval_minutes) {
    const char *api_key = getenv("OPENAI_API_KEY");
    if (!api_key || api_key[0] == '\0') {
        fprintf(stderr, "kosu: OPENAI_API_KEY not set\n");
        return;
    }

    /* Build a compact JSON summary string for the prompt */
    char summary_buf[8192];
    int spos = 0;

    spos += snprintf(summary_buf + spos, sizeof(summary_buf) - (size_t)spos,
                     "{\"date\":\"%s\","
                     "\"total_samples\":%d,"
                     "\"estimated_total_minutes\":%d,"
                     "\"by_category\":[",
                     date_str, total_samples, total_minutes);

    for (size_t i = 0; i < by_cat->len && spos < (int)sizeof(summary_buf) - 100; i++) {
        char esc[512];
        json_escape(by_cat->entries[i].name, esc, sizeof(esc));
        int mins = by_cat->entries[i].count * interval_minutes;
        spos += snprintf(summary_buf + spos, sizeof(summary_buf) - (size_t)spos,
                         "{\"category\":\"%s\",\"minutes\":%d}%s",
                         esc, mins, (i + 1 < by_cat->len) ? "," : "");
    }
    spos += snprintf(summary_buf + spos, sizeof(summary_buf) - (size_t)spos,
                     "],\"by_app\":[");
    /* Top 10 apps */
    size_t top_app = (by_app->len < 10) ? by_app->len : 10;
    for (size_t i = 0; i < top_app && spos < (int)sizeof(summary_buf) - 100; i++) {
        char esc[512];
        json_escape(by_app->entries[i].name, esc, sizeof(esc));
        int mins = by_app->entries[i].count * interval_minutes;
        spos += snprintf(summary_buf + spos, sizeof(summary_buf) - (size_t)spos,
                         "{\"app\":\"%s\",\"minutes\":%d}%s",
                         esc, mins, (i + 1 < top_app) ? "," : "");
    }
    spos += snprintf(summary_buf + spos, sizeof(summary_buf) - (size_t)spos, "]}");

    /* Build the prompt object (will be JSON-encoded as a string value) */
    /* We double-encode: the text field contains a JSON string that is itself JSON */
    /* Escape the summary for embedding in a JSON string */
    char summary_esc[16384];
    json_escape(summary_buf, summary_esc, sizeof(summary_esc));

    /* Instruction in Japanese */
    const char *instruction =
        "上記のPC作業ログを元に、今日の作業内容を日本語で簡潔にサマリーしてください。"
        "主にどんな作業をしていたか、特徴的なパターンがあれば指摘してください。";

    char instruction_esc[1024];
    json_escape(instruction, instruction_esc, sizeof(instruction_esc));

    /* Write payload to /tmp/kosu_ai_payload.json */
    FILE *fp = fopen("/tmp/kosu_ai_payload.json", "w");
    if (!fp) {
        fprintf(stderr, "kosu: cannot write AI payload\n");
        return;
    }

    fprintf(fp,
            "{"
            "\"model\":\"%s\","
            "\"input\":["
              "{"
                "\"role\":\"user\","
                "\"content\":["
                  "{"
                    "\"type\":\"input_text\","
                    "\"text\":\"{\\\"date\\\":\\\"%s\\\","
                              "\\\"summary\\\":\\\"%s\\\","
                              "\\\"instruction\\\":\\\"%s\\\"}\""
                  "}"
                "]"
              "}"
            "]"
            "}",
            model,
            date_str,
            summary_esc,
            instruction_esc);
    fclose(fp);

    /* Build curl command */
    char curl_cmd[4096];
    snprintf(curl_cmd, sizeof(curl_cmd),
             "curl -s -X POST https://api.openai.com/v1/responses "
             "-H \"Content-Type: application/json\" "
             "-H \"Authorization: Bearer %s\" "
             "-d @/tmp/kosu_ai_payload.json",
             api_key);

    FILE *curl_fp = popen(curl_cmd, "r");
    if (!curl_fp) {
        fprintf(stderr, "kosu: curl failed\n");
        return;
    }

    /* Read response */
    char response[65536];
    size_t n = fread(response, 1, sizeof(response) - 1, curl_fp);
    response[n] = '\0';
    pclose(curl_fp);

    /* Extract output_text from response using simple string search */
    /* Response format contains "output_text":"..." */
    const char *marker = "\"output_text\":\"";
    const char *found = strstr(response, marker);
    if (!found) {
        /* Try alternate: "text":"..." inside output array */
        marker = "\"text\":\"";
        found = strstr(response, marker);
    }
    if (found) {
        found += strlen(marker);
        /* Decode the JSON string value */
        char ai_text[16384];
        size_t i = 0;
        while (*found && i < sizeof(ai_text) - 1) {
            if (*found == '\\') {
                found++;
                if (!*found) break;
                if (*found == '"')       { ai_text[i++] = '"'; }
                else if (*found == '\\') { ai_text[i++] = '\\'; }
                else if (*found == 'n')  { ai_text[i++] = '\n'; }
                else if (*found == 'r')  { ai_text[i++] = '\r'; }
                else if (*found == 't')  { ai_text[i++] = '\t'; }
                else                     { ai_text[i++] = *found; }
                found++;
            } else if (*found == '"') {
                break;
            } else {
                ai_text[i++] = *found++;
            }
        }
        ai_text[i] = '\0';
        printf("\n--- AI Summary ---\n%s\n", ai_text);
    } else {
        fprintf(stderr, "kosu: could not extract AI response\n");
        fprintf(stderr, "Response: %s\n", response);
    }
}

/* ------------------------------------------------------------------ */
/* report_day                                                           */
/* ------------------------------------------------------------------ */

void report_day(const char *date_str, int with_ai, const char *model,
                int interval_minutes) {
    char log_path[1024];
    get_log_path_for_date(date_str, log_path, sizeof(log_path));

    FILE *fp = fopen(log_path, "r");
    if (!fp) {
        printf("No data for %s (file not found: %s)\n", date_str, log_path);
        return;
    }

    EntryArray by_app, by_cat, top_titles;
    ea_init(&by_app);
    ea_init(&by_cat);
    ea_init(&top_titles);

    int total_samples = 0;
    char line[8192];

    while (fgets(line, sizeof(line), fp)) {
        /* Remove trailing newline */
        size_t len = strlen(line);
        if (len > 0 && line[len - 1] == '\n') line[len - 1] = '\0';
        if (line[0] == '\0') continue;

        total_samples++;

        char app_name[512]    = {0};
        char category[128]    = {0};
        char browser_title[512] = {0};
        char window_title[512]  = {0};

        json_get_string(line, "app_name",     app_name,     sizeof(app_name));
        json_get_string(line, "category",     category,     sizeof(category));
        json_get_string(line, "browser_title",browser_title,sizeof(browser_title));
        json_get_string(line, "window_title", window_title, sizeof(window_title));

        ea_add(&by_app, app_name);
        ea_add(&by_cat, category);

        /* title = browser_title || window_title || app_name */
        const char *title = (browser_title[0] != '\0') ? browser_title :
                            (window_title[0]  != '\0') ? window_title  :
                                                          app_name;
        ea_add(&top_titles, title);
    }
    fclose(fp);

    ea_sort(&by_app);
    ea_sort(&by_cat);
    ea_sort(&top_titles);

    int total_minutes = total_samples * interval_minutes;

    /* --- JSON summary --- */
    printf("{\n");
    printf("  \"date\": \"%s\",\n", date_str);
    printf("  \"total_samples\": %d,\n", total_samples);
    printf("  \"estimated_total_minutes\": %d,\n", total_minutes);
    printf("  \"by_app\":\n");
    print_entry_array_json(&by_app, interval_minutes);
    printf(",\n");
    printf("  \"by_category\":\n");
    print_entry_array_json(&by_cat, interval_minutes);
    printf(",\n");
    printf("  \"top_titles\":\n");
    /* Top 20 titles */
    {
        EntryArray top20 = top_titles;
        size_t orig_len = top20.len;
        if (top20.len > 20) top20.len = 20;
        print_entry_array_json(&top20, interval_minutes);
        top_titles.len = orig_len;
    }
    printf("\n}\n");

    /* --- Japanese narrative --- */
    printf("\n%s の推定稼働時間は %d 分です。", date_str, total_minutes);

    /* Main categories */
    if (by_cat.len > 0) {
        printf("主な内訳は ");
        size_t show = (by_cat.len < 3) ? by_cat.len : 3;
        for (size_t i = 0; i < show; i++) {
            int mins = by_cat.entries[i].count * interval_minutes;
            printf("%s %dh", by_cat.entries[i].name, mins / 60);
            if (i + 1 < show) printf(", ");
        }
        printf("。");
    }

    /* Top apps */
    if (by_app.len > 0) {
        printf("よく使ったアプリは ");
        size_t show = (by_app.len < 3) ? by_app.len : 3;
        for (size_t i = 0; i < show; i++) {
            int mins = by_app.entries[i].count * interval_minutes;
            printf("%s %dh", by_app.entries[i].name, mins / 60);
            if (i + 1 < show) printf(", ");
        }
        printf("。");
    }
    printf("\n");

    /* --- AI summary --- */
    if (with_ai) {
        call_openai_ai(date_str, model, total_samples, total_minutes,
                       &by_app, &by_cat, interval_minutes);
    }

    ea_free(&by_app);
    ea_free(&by_cat);
    ea_free(&top_titles);
}
