#include "collect.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>

/* ------------------------------------------------------------------ */
/* Internal helpers                                                     */
/* ------------------------------------------------------------------ */

/* Trim leading/trailing whitespace in place. Returns pointer to trimmed string. */
static char *trim(char *s) {
    while (isspace((unsigned char)*s)) s++;
    if (*s == '\0') return s;
    char *end = s + strlen(s) - 1;
    while (end > s && isspace((unsigned char)*end)) end--;
    *(end + 1) = '\0';
    return s;
}

/* Run a script file via osascript and capture stdout into buf (up to size-1 bytes). */
static int run_osascript(const char *script_path, char *buf, size_t size) {
    char cmd[4096];
    snprintf(cmd, sizeof(cmd), "osascript %s 2>/dev/null", script_path);
    FILE *fp = popen(cmd, "r");
    if (!fp) return -1;
    size_t n = fread(buf, 1, size - 1, fp);
    buf[n] = '\0';
    pclose(fp);
    return 0;
}

/* Write an AppleScript to /tmp/kosu_script.scpt and run it.
 * Returns freshly allocated string on success, NULL on failure.
 * Caller must not free (uses static buffer).                          */
static int run_applescript(const char *script, char *buf, size_t size) {
    const char *path = "/tmp/kosu_script.scpt";
    FILE *f = fopen(path, "w");
    if (!f) return -1;
    fputs(script, f);
    fclose(f);
    return run_osascript(path, buf, size);
}

/* ------------------------------------------------------------------ */
/* Classification                                                       */
/* ------------------------------------------------------------------ */

/*
 * Matches the Python classify logic.
 * Priority: development > terminal > communication > browser >
 *           research > design > meeting > other
 */
static void classify(const char *app, const char *win_title,
                     const char *b_url, const char *b_title,
                     char *cat, size_t cat_size) {
    /* Lowercase versions for matching */
    char app_lc[FIELD_MAX];
    char url_lc[FIELD_MAX];
    char title_lc[FIELD_MAX];

    /* Copy and lowercase */
    size_t i;
    for (i = 0; app[i] && i < sizeof(app_lc) - 1; i++)
        app_lc[i] = (char)tolower((unsigned char)app[i]);
    app_lc[i] = '\0';

    for (i = 0; b_url[i] && i < sizeof(url_lc) - 1; i++)
        url_lc[i] = (char)tolower((unsigned char)b_url[i]);
    url_lc[i] = '\0';

    const char *title = (b_title[0] != '\0') ? b_title : win_title;
    for (i = 0; title[i] && i < sizeof(title_lc) - 1; i++)
        title_lc[i] = (char)tolower((unsigned char)title[i]);
    title_lc[i] = '\0';

    /* -- development -- */
    const char *dev_apps[] = {
        "xcode", "code", "cursor", "visual studio", "intellij", "pycharm",
        "webstorm", "clion", "goland", "rubymine", "android studio", "vim",
        "neovim", "emacs", "sublime text", "atom", "nova", "bbedit",
        "textmate", "coderunner", NULL
    };
    for (int j = 0; dev_apps[j]; j++) {
        if (strstr(app_lc, dev_apps[j])) {
            snprintf(cat, cat_size, "development");
            return;
        }
    }
    const char *dev_urls[] = {
        "github.com", "gitlab.com", "bitbucket.org", "stackoverflow.com",
        "localhost", "127.0.0.1", "codepen.io", "replit.com", "jsfiddle.net",
        "codesandbox.io", NULL
    };
    for (int j = 0; dev_urls[j]; j++) {
        if (strstr(url_lc, dev_urls[j])) {
            snprintf(cat, cat_size, "development");
            return;
        }
    }

    /* -- terminal -- */
    const char *term_apps[] = {
        "terminal", "iterm", "warp", "hyper", "kitty", "alacritty",
        "ghostty", NULL
    };
    for (int j = 0; term_apps[j]; j++) {
        if (strstr(app_lc, term_apps[j])) {
            snprintf(cat, cat_size, "terminal");
            return;
        }
    }

    /* -- communication -- */
    const char *comm_apps[] = {
        "slack", "discord", "teams", "zoom", "skype", "webex",
        "messages", "mail", "outlook", "spark", "airmail", "mimestream",
        "telegram", "whatsapp", "signal", "line", NULL
    };
    for (int j = 0; comm_apps[j]; j++) {
        if (strstr(app_lc, comm_apps[j])) {
            snprintf(cat, cat_size, "communication");
            return;
        }
    }
    const char *comm_urls[] = {
        "slack.com", "discord.com", "teams.microsoft.com",
        "mail.google.com", "outlook.live.com", "outlook.office.com", NULL
    };
    for (int j = 0; comm_urls[j]; j++) {
        if (strstr(url_lc, comm_urls[j])) {
            snprintf(cat, cat_size, "communication");
            return;
        }
    }

    /* -- browser -- */
    const char *browser_apps[] = {
        "safari", "chrome", "firefox", "arc", "brave", "edge",
        "opera", "vivaldi", "chromium", NULL
    };
    for (int j = 0; browser_apps[j]; j++) {
        if (strstr(app_lc, browser_apps[j])) {
            /* check research URLs first */
            const char *res_urls[] = {
                "wikipedia.org", "scholar.google", "arxiv.org", "pubmed",
                "jstor.org", "researchgate.net", "semanticscholar.org",
                "docs.", "documentation", "devdocs.io", "mdn", "man7.org", NULL
            };
            for (int k = 0; res_urls[k]; k++) {
                if (strstr(url_lc, res_urls[k]) ||
                    strstr(title_lc, res_urls[k])) {
                    snprintf(cat, cat_size, "research");
                    return;
                }
            }
            snprintf(cat, cat_size, "browser");
            return;
        }
    }

    /* -- research -- */
    const char *res_apps[] = {
        "zotero", "mendeley", "papers", "readkit", "reeder", NULL
    };
    for (int j = 0; res_apps[j]; j++) {
        if (strstr(app_lc, res_apps[j])) {
            snprintf(cat, cat_size, "research");
            return;
        }
    }

    /* -- design -- */
    const char *des_apps[] = {
        "figma", "sketch", "adobe", "affinity", "canva", "pixelmator",
        "procreate", "blender", "cinema 4d", "maya", "photoshop",
        "illustrator", "indesign", "lightroom", NULL
    };
    for (int j = 0; des_apps[j]; j++) {
        if (strstr(app_lc, des_apps[j])) {
            snprintf(cat, cat_size, "design");
            return;
        }
    }

    /* -- meeting -- */
    const char *meet_apps[] = {
        "zoom", "teams", "webex", "google meet", "facetime", NULL
    };
    for (int j = 0; meet_apps[j]; j++) {
        if (strstr(app_lc, meet_apps[j])) {
            snprintf(cat, cat_size, "meeting");
            return;
        }
    }
    const char *meet_urls[] = {
        "meet.google.com", "zoom.us", "whereby.com", "around.co", NULL
    };
    for (int j = 0; meet_urls[j]; j++) {
        if (strstr(url_lc, meet_urls[j])) {
            snprintf(cat, cat_size, "meeting");
            return;
        }
    }

    snprintf(cat, cat_size, "other");
}

/* ------------------------------------------------------------------ */
/* Timestamp                                                            */
/* ------------------------------------------------------------------ */

static void fill_timestamp(char *buf, size_t size) {
    time_t now = time(NULL);
    struct tm tm_local;
    localtime_r(&now, &tm_local);
    /* Format: 2026-05-16T09:00:00+09:00 */
    char base[32];
    strftime(base, sizeof(base), "%Y-%m-%dT%H:%M:%S", &tm_local);
    long off = tm_local.tm_gmtoff; /* seconds east of UTC */
    int sign = (off >= 0) ? 1 : -1;
    if (off < 0) off = -off;
    int hh = (int)(off / 3600);
    int mm = (int)((off % 3600) / 60);
    snprintf(buf, size, "%s%c%02d:%02d", base, (sign >= 0) ? '+' : '-', hh, mm);
}

/* ------------------------------------------------------------------ */
/* Known browsers                                                       */
/* ------------------------------------------------------------------ */

typedef struct {
    const char *app_name;   /* exact match from osascript */
    const char *script;     /* AppleScript to get title+URL */
    int has_url;
} BrowserInfo;

/*
 * AppleScript for Chromium-based browsers:
 *   returns title & linefeed & URL
 */
#define CHROME_SCRIPT(bundle) \
    "tell application \"" bundle "\"\n" \
    "  set t to title of active tab of front window\n" \
    "  set u to URL of active tab of front window\n" \
    "  return t & linefeed & u\n" \
    "end tell\n"

#define SAFARI_SCRIPT \
    "tell application \"Safari\"\n" \
    "  set t to name of current tab of front window\n" \
    "  set u to URL of current tab of front window\n" \
    "  return t & linefeed & u\n" \
    "end tell\n"

#define FIREFOX_SCRIPT \
    "tell application \"Firefox\"\n" \
    "  set t to name of front window\n" \
    "  return t & linefeed\n" \
    "end tell\n"

static const struct {
    const char *app_keyword; /* substring match on app_name */
    const char *script;
    int has_url;
} BROWSERS[] = {
    { "Google Chrome",  CHROME_SCRIPT("Google Chrome"),  1 },
    { "Chromium",       CHROME_SCRIPT("Chromium"),       1 },
    { "Brave Browser",  CHROME_SCRIPT("Brave Browser"),  1 },
    { "Microsoft Edge", CHROME_SCRIPT("Microsoft Edge"), 1 },
    { "Arc",            CHROME_SCRIPT("Arc"),            1 },
    { "Safari",         SAFARI_SCRIPT,                   1 },
    { "Firefox",        FIREFOX_SCRIPT,                  0 },
    { NULL, NULL, 0 }
};

/* ------------------------------------------------------------------ */
/* collect_sample                                                       */
/* ------------------------------------------------------------------ */

int collect_sample(ActivitySample *sample) {
    memset(sample, 0, sizeof(*sample));
    fill_timestamp(sample->timestamp, sizeof(sample->timestamp));

    /* --- Get frontmost app + window title --- */
    static const char *frontmost_script =
        "tell application \"System Events\"\n"
        "  set frontApp to first application process whose frontmost is true\n"
        "  set appName to name of frontApp\n"
        "  set windowTitle to \"\"\n"
        "  try\n"
        "    set windowTitle to name of front window of frontApp\n"
        "  end try\n"
        "  return appName & linefeed & windowTitle\n"
        "end tell\n";

    char out[FIELD_MAX * 2];
    if (run_applescript(frontmost_script, out, sizeof(out)) != 0) {
        snprintf(sample->app_name, sizeof(sample->app_name), "Unknown");
        snprintf(sample->category, sizeof(sample->category), "other");
        return 0;
    }

    /* Split on first linefeed */
    char *lf = strchr(out, '\n');
    if (lf) {
        *lf = '\0';
        char *app = trim(out);
        char *win = trim(lf + 1);
        snprintf(sample->app_name, sizeof(sample->app_name), "%s", app);
        snprintf(sample->window_title, sizeof(sample->window_title), "%s", win);
    } else {
        char *app = trim(out);
        snprintf(sample->app_name, sizeof(sample->app_name), "%s", app);
    }

    /* --- Check if it's a known browser --- */
    for (int i = 0; BROWSERS[i].app_keyword != NULL; i++) {
        if (strstr(sample->app_name, BROWSERS[i].app_keyword) != NULL) {
            char bout[FIELD_MAX * 2];
            if (run_applescript(BROWSERS[i].script, bout, sizeof(bout)) == 0) {
                char *blf = strchr(bout, '\n');
                if (blf) {
                    *blf = '\0';
                    char *btitle = trim(bout);
                    char *burl   = trim(blf + 1);
                    snprintf(sample->browser_title, sizeof(sample->browser_title),
                             "%s", btitle);
                    if (BROWSERS[i].has_url) {
                        snprintf(sample->browser_url, sizeof(sample->browser_url),
                                 "%s", burl);
                    }
                } else {
                    char *btitle = trim(bout);
                    snprintf(sample->browser_title, sizeof(sample->browser_title),
                             "%s", btitle);
                }
            }
            break;
        }
    }

    /* --- Classify --- */
    classify(sample->app_name, sample->window_title,
             sample->browser_url, sample->browser_title,
             sample->category, sizeof(sample->category));

    return 0;
}
