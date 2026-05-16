#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "collect.h"
#include "log.h"
#include "monitor.h"
#include "report.h"
#include "util.h"

/* ------------------------------------------------------------------ */
/* Usage                                                                */
/* ------------------------------------------------------------------ */

static void usage(void) {
    fprintf(stderr,
        "Usage: kosu <command> [options]\n"
        "\n"
        "Commands:\n"
        "  start [--interval N]       Start background monitor (default 30s)\n"
        "  stop                       Stop background monitor\n"
        "  status                     Show monitor status and latest sample\n"
        "  sample                     Collect and print one sample as JSON\n"
        "  run-monitor [--interval N] Internal: run the sample loop\n"
        "  report [DATE] [options]    Show daily report\n"
        "    DATE: today|yesterday|YYYY-MM-DD  (default: today)\n"
        "    --with-ai                Append AI narrative (requires OPENAI_API_KEY)\n"
        "    --model MODEL            OpenAI model (default: gpt-4o)\n"
        "    --interval-minutes N     Sampling interval in minutes (default: 1)\n"
        "\n"
    );
}

/* ------------------------------------------------------------------ */
/* Argument helpers                                                     */
/* ------------------------------------------------------------------ */

/* Return the value of --flag in argv[start..argc-1], or NULL. */
static const char *get_flag_value(int argc, char *argv[], int start,
                                   const char *flag) {
    for (int i = start; i < argc - 1; i++) {
        if (strcmp(argv[i], flag) == 0) {
            return argv[i + 1];
        }
    }
    return NULL;
}

static int has_flag(int argc, char *argv[], int start, const char *flag) {
    for (int i = start; i < argc; i++) {
        if (strcmp(argv[i], flag) == 0) return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* main                                                                 */
/* ------------------------------------------------------------------ */

int main(int argc, char *argv[]) {
    if (argc < 2) {
        usage();
        return 1;
    }

    const char *cmd = argv[1];

    /* ---- start ---- */
    if (strcmp(cmd, "start") == 0) {
        int interval = 30;
        const char *iv = get_flag_value(argc, argv, 2, "--interval");
        if (iv) interval = atoi(iv);
        if (interval <= 0) interval = 30;
        start_monitor(interval);
        return 0;
    }

    /* ---- stop ---- */
    if (strcmp(cmd, "stop") == 0) {
        stop_monitor();
        return 0;
    }

    /* ---- status ---- */
    if (strcmp(cmd, "status") == 0) {
        print_status();
        return 0;
    }

    /* ---- sample ---- */
    if (strcmp(cmd, "sample") == 0) {
        ensure_dirs();
        ActivitySample sample;
        if (collect_sample(&sample) != 0) {
            fprintf(stderr, "kosu: failed to collect sample\n");
            return 1;
        }
        print_sample_json(&sample);
        return 0;
    }

    /* ---- run-monitor ---- */
    if (strcmp(cmd, "run-monitor") == 0) {
        int interval = 30;
        const char *iv = get_flag_value(argc, argv, 2, "--interval");
        if (iv) interval = atoi(iv);
        if (interval <= 0) interval = 30;
        ensure_dirs();
        monitor_loop(interval);
        return 0;
    }

    /* ---- report ---- */
    if (strcmp(cmd, "report") == 0) {
        /* Defaults */
        char date_str[32] = "today";
        int with_ai = 0;
        const char *model = "gpt-4o";
        int interval_minutes = 1;

        /* First non-flag argument after "report" is the date */
        int date_set = 0;
        for (int i = 2; i < argc; i++) {
            if (argv[i][0] == '-') continue; /* skip flags */
            if (!date_set) {
                snprintf(date_str, sizeof(date_str), "%s", argv[i]);
                date_set = 1;
            }
        }

        if (has_flag(argc, argv, 2, "--with-ai")) with_ai = 1;

        const char *model_arg = get_flag_value(argc, argv, 2, "--model");
        if (model_arg) model = model_arg;

        const char *iv_arg = get_flag_value(argc, argv, 2, "--interval-minutes");
        if (iv_arg) {
            interval_minutes = atoi(iv_arg);
            if (interval_minutes <= 0) interval_minutes = 1;
        }

        /* Parse date */
        char resolved_date[32];
        if (parse_date(date_str, resolved_date, sizeof(resolved_date)) != 0) {
            fprintf(stderr, "kosu: invalid date '%s'\n", date_str);
            return 1;
        }

        report_day(resolved_date, with_ai, model, interval_minutes);
        return 0;
    }

    /* Unknown command */
    fprintf(stderr, "kosu: unknown command '%s'\n", cmd);
    usage();
    return 1;
}
