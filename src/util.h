#ifndef UTIL_H
#define UTIL_H

#include <stddef.h>

/* Escape src for JSON and write into dst (null-terminated, at most size bytes). */
void json_escape(const char *src, char *dst, size_t size);

/* Return the base data directory (KOSU_TRACKER_HOME or ~/.local/share/kosu-tracker). */
void get_app_dir(char *buf, size_t size);

/* Return the log directory path. */
void get_log_dir(char *buf, size_t size);

/* Return the state directory path. */
void get_state_dir(char *buf, size_t size);

/* Return the PID file path. */
void get_pid_file(char *buf, size_t size);

/* Return the latest.json file path. */
void get_latest_file(char *buf, size_t size);

/* Return the log file path for the given ISO date string (YYYY-MM-DD). */
void get_log_path_for_date(const char *date_str, char *buf, size_t size);

/* mkdir -p equivalent. Returns 0 on success, -1 on failure. */
int ensure_dir(const char *path);

#endif /* UTIL_H */
