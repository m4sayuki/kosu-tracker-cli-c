#ifndef LOG_H
#define LOG_H

#include "collect.h"

/* Create log and state directories if they don't exist. */
void ensure_dirs(void);

/* Append a compact JSON line to today's log file. */
void write_sample_jsonl(const ActivitySample *sample);

/* Write a pretty-printed JSON object to latest.json. */
void write_sample_latest(const ActivitySample *sample);

/* Print a pretty-printed JSON object to stdout. */
void print_sample_json(const ActivitySample *sample);

#endif /* LOG_H */
