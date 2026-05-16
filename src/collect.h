#ifndef COLLECT_H
#define COLLECT_H

/* Maximum field buffer sizes. */
#define FIELD_MAX 2048

typedef struct {
    char timestamp[64];      /* ISO 8601 with timezone offset */
    char app_name[FIELD_MAX];
    char window_title[FIELD_MAX];
    char browser_url[FIELD_MAX];
    char browser_title[FIELD_MAX];
    char category[64];
} ActivitySample;

/*
 * Collect one activity sample.
 * Fills all fields of *sample.
 * Returns 0 on success, -1 on failure.
 */
int collect_sample(ActivitySample *sample);

#endif /* COLLECT_H */
