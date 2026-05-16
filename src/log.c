#include "log.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* ------------------------------------------------------------------ */
/* Internal helpers                                                     */
/* ------------------------------------------------------------------ */

/* Write a JSON field.  If value is empty string, write null. */
static void write_json_field(FILE *fp, const char *key, const char *value,
                             int pretty, int indent, int trailing_comma) {
    char esc[FIELD_MAX * 2];
    const char *spaces = pretty ? "  " : "";
    /* indent */
    if (pretty) {
        for (int i = 0; i < indent; i++) fputs(spaces, fp);
    }
    if (value == NULL || value[0] == '\0') {
        fprintf(fp, "\"%s\": null", key);
    } else {
        json_escape(value, esc, sizeof(esc));
        fprintf(fp, "\"%s\": \"%s\"", key, esc);
    }
    if (trailing_comma) fputc(',', fp);
    if (pretty) fputc('\n', fp);
}

static void get_today_date(char *buf, size_t size) {
    time_t now = time(NULL);
    struct tm tm_local;
    localtime_r(&now, &tm_local);
    strftime(buf, size, "%Y-%m-%d", &tm_local);
}

/* ------------------------------------------------------------------ */
/* Public functions                                                     */
/* ------------------------------------------------------------------ */

void ensure_dirs(void) {
    char log_dir[1024];
    char state_dir[1024];
    get_log_dir(log_dir, sizeof(log_dir));
    get_state_dir(state_dir, sizeof(state_dir));
    ensure_dir(log_dir);
    ensure_dir(state_dir);
}

/* Compact JSON line (one line, no spaces). */
static void write_sample_json_compact(FILE *fp, const ActivitySample *sample) {
    char esc[FIELD_MAX * 2];

    fputc('{', fp);

    /* timestamp */
    json_escape(sample->timestamp, esc, sizeof(esc));
    fprintf(fp, "\"timestamp\":\"%s\"", esc);

    /* app_name */
    fputc(',', fp);
    if (sample->app_name[0] == '\0') {
        fputs("\"app_name\":null", fp);
    } else {
        json_escape(sample->app_name, esc, sizeof(esc));
        fprintf(fp, "\"app_name\":\"%s\"", esc);
    }

    /* window_title */
    fputc(',', fp);
    if (sample->window_title[0] == '\0') {
        fputs("\"window_title\":null", fp);
    } else {
        json_escape(sample->window_title, esc, sizeof(esc));
        fprintf(fp, "\"window_title\":\"%s\"", esc);
    }

    /* browser_url */
    fputc(',', fp);
    if (sample->browser_url[0] == '\0') {
        fputs("\"browser_url\":null", fp);
    } else {
        json_escape(sample->browser_url, esc, sizeof(esc));
        fprintf(fp, "\"browser_url\":\"%s\"", esc);
    }

    /* browser_title */
    fputc(',', fp);
    if (sample->browser_title[0] == '\0') {
        fputs("\"browser_title\":null", fp);
    } else {
        json_escape(sample->browser_title, esc, sizeof(esc));
        fprintf(fp, "\"browser_title\":\"%s\"", esc);
    }

    /* category */
    fputc(',', fp);
    if (sample->category[0] == '\0') {
        fputs("\"category\":null", fp);
    } else {
        json_escape(sample->category, esc, sizeof(esc));
        fprintf(fp, "\"category\":\"%s\"", esc);
    }

    fputs("}\n", fp);
}

/* Pretty JSON (2-space indent). */
static void write_sample_json_pretty(FILE *fp, const ActivitySample *sample) {
    fputs("{\n", fp);
    write_json_field(fp, "timestamp",    sample->timestamp,    1, 1, 1);
    write_json_field(fp, "app_name",     sample->app_name,     1, 1, 1);
    write_json_field(fp, "window_title", sample->window_title, 1, 1, 1);
    write_json_field(fp, "browser_url",  sample->browser_url,  1, 1, 1);
    write_json_field(fp, "browser_title",sample->browser_title,1, 1, 1);
    write_json_field(fp, "category",     sample->category,     1, 1, 0);
    fputs("}\n", fp);
}

void write_sample_jsonl(const ActivitySample *sample) {
    char date[32];
    char path[1024];
    get_today_date(date, sizeof(date));
    get_log_path_for_date(date, path, sizeof(path));

    FILE *fp = fopen(path, "a");
    if (!fp) {
        fprintf(stderr, "kosu: cannot open log file %s\n", path);
        return;
    }
    write_sample_json_compact(fp, sample);
    fclose(fp);
}

void write_sample_latest(const ActivitySample *sample) {
    char path[1024];
    get_latest_file(path, sizeof(path));

    FILE *fp = fopen(path, "w");
    if (!fp) {
        fprintf(stderr, "kosu: cannot write latest.json %s\n", path);
        return;
    }
    write_sample_json_pretty(fp, sample);
    fclose(fp);
}

void print_sample_json(const ActivitySample *sample) {
    write_sample_json_pretty(stdout, sample);
}
