#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
#include <unistd.h>

void json_escape(const char *src, char *dst, size_t size) {
    if (!src || !dst || size == 0) return;
    size_t di = 0;
    for (size_t i = 0; src[i] != '\0' && di + 2 < size; i++) {
        unsigned char c = (unsigned char)src[i];
        if (c == '"') {
            if (di + 2 >= size) break;
            dst[di++] = '\\';
            dst[di++] = '"';
        } else if (c == '\\') {
            if (di + 2 >= size) break;
            dst[di++] = '\\';
            dst[di++] = '\\';
        } else if (c == '\n') {
            if (di + 2 >= size) break;
            dst[di++] = '\\';
            dst[di++] = 'n';
        } else if (c == '\r') {
            if (di + 2 >= size) break;
            dst[di++] = '\\';
            dst[di++] = 'r';
        } else if (c == '\t') {
            if (di + 2 >= size) break;
            dst[di++] = '\\';
            dst[di++] = 't';
        } else if (c < 0x20) {
            if (di + 6 >= size) break;
            snprintf(dst + di, size - di, "\\u%04x", c);
            di += 6;
        } else {
            dst[di++] = (char)c;
        }
    }
    dst[di] = '\0';
}

void get_app_dir(char *buf, size_t size) {
    const char *env = getenv("KOSU_TRACKER_HOME");
    if (env && env[0] != '\0') {
        snprintf(buf, size, "%s", env);
        return;
    }
    const char *home = getenv("HOME");
    if (!home || home[0] == '\0') {
        home = "/tmp";
    }
    snprintf(buf, size, "%s/.local/share/kosu-tracker", home);
}

void get_log_dir(char *buf, size_t size) {
    char app[1024];
    get_app_dir(app, sizeof(app));
    snprintf(buf, size, "%s/logs", app);
}

void get_state_dir(char *buf, size_t size) {
    char app[1024];
    get_app_dir(app, sizeof(app));
    snprintf(buf, size, "%s/state", app);
}

void get_pid_file(char *buf, size_t size) {
    char state[1024];
    get_state_dir(state, sizeof(state));
    snprintf(buf, size, "%s/monitor.pid", state);
}

void get_latest_file(char *buf, size_t size) {
    char state[1024];
    get_state_dir(state, sizeof(state));
    snprintf(buf, size, "%s/latest.json", state);
}

void get_log_path_for_date(const char *date_str, char *buf, size_t size) {
    char log_dir[1024];
    get_log_dir(log_dir, sizeof(log_dir));
    snprintf(buf, size, "%s/%s.jsonl", log_dir, date_str);
}

/* Recursive mkdir -p. */
int ensure_dir(const char *path) {
    char tmp[4096];
    snprintf(tmp, sizeof(tmp), "%s", path);
    size_t len = strlen(tmp);
    /* Remove trailing slash */
    if (len > 1 && tmp[len - 1] == '/') {
        tmp[len - 1] = '\0';
    }
    /* Walk through each component */
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(tmp, 0755) != 0 && errno != EEXIST) {
                return -1;
            }
            *p = '/';
        }
    }
    if (mkdir(tmp, 0755) != 0 && errno != EEXIST) {
        return -1;
    }
    return 0;
}
