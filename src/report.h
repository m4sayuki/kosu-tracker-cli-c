#ifndef REPORT_H
#define REPORT_H

#include <stddef.h>

/*
 * Parse a date argument: "today", "yesterday", or "YYYY-MM-DD".
 * Fills date_str (size bytes) with the ISO date.
 * Returns 0 on success, -1 on failure.
 */
int parse_date(const char *value, char *date_str, size_t size);

/*
 * Read the JSONL log for date_str, aggregate, print summary, and
 * optionally call the OpenAI API for an AI narrative.
 */
void report_day(const char *date_str, int with_ai, const char *model,
                int interval_minutes);

#endif /* REPORT_H */
