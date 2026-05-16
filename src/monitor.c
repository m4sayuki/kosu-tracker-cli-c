#include "monitor.h"
#include "collect.h"
#include "log.h"
#include "util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>
#include <mach-o/dyld.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Signal handling for monitor_loop                                     */
/* ------------------------------------------------------------------ */

static volatile sig_atomic_t g_stop = 0;

static void handle_signal(int sig) {
    (void)sig;
    g_stop = 1;
}

/* ------------------------------------------------------------------ */
/* PID file helpers                                                     */
/* ------------------------------------------------------------------ */

pid_t read_pid(void) {
    char pid_file[1024];
    get_pid_file(pid_file, sizeof(pid_file));

    FILE *fp = fopen(pid_file, "r");
    if (!fp) return -1;

    pid_t pid = -1;
    if (fscanf(fp, "%d", &pid) != 1) pid = -1;
    fclose(fp);
    return pid;
}

int is_pid_running(pid_t pid) {
    if (pid <= 0) return 0;
    return (kill(pid, 0) == 0) ? 1 : 0;
}

static void write_pid_file(pid_t pid) {
    char pid_file[1024];
    get_pid_file(pid_file, sizeof(pid_file));

    FILE *fp = fopen(pid_file, "w");
    if (!fp) {
        fprintf(stderr, "kosu: cannot write PID file %s\n", pid_file);
        return;
    }
    fprintf(fp, "%d\n", (int)pid);
    fclose(fp);
}

static void remove_pid_file(void) {
    char pid_file[1024];
    get_pid_file(pid_file, sizeof(pid_file));
    unlink(pid_file);
}

/* ------------------------------------------------------------------ */
/* monitor_loop                                                         */
/* ------------------------------------------------------------------ */

void monitor_loop(int interval_seconds) {
    /* Write our PID */
    write_pid_file(getpid());

    /* Install signal handlers */
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_signal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT,  &sa, NULL);

    while (!g_stop) {
        ActivitySample sample;
        if (collect_sample(&sample) == 0) {
            write_sample_jsonl(&sample);
            write_sample_latest(&sample);
        }

        /* Sleep in 1-second chunks so signals are handled promptly. */
        for (int i = 0; i < interval_seconds && !g_stop; i++) {
            sleep(1);
        }
    }

    remove_pid_file();
}

/* ------------------------------------------------------------------ */
/* start_monitor                                                        */
/* ------------------------------------------------------------------ */

void start_monitor(int interval_seconds) {
    /* Ensure directories exist */
    ensure_dirs();

    /* Check if already running */
    pid_t existing = read_pid();
    if (existing > 0 && is_pid_running(existing)) {
        fprintf(stderr, "kosu: monitor is already running (PID %d)\n",
                (int)existing);
        exit(1);
    }

    /* Get path to self */
    char self_path[4096];
    uint32_t self_size = (uint32_t)sizeof(self_path);
    if (_NSGetExecutablePath(self_path, &self_size) != 0) {
        fprintf(stderr, "kosu: cannot determine executable path\n");
        exit(1);
    }

    /* Build interval string */
    char interval_str[32];
    snprintf(interval_str, sizeof(interval_str), "%d", interval_seconds);

    pid_t child = fork();
    if (child < 0) {
        perror("fork");
        exit(1);
    }

    if (child == 0) {
        /* Child: create new session, redirect stdio, exec self */
        setsid();

        int devnull = open("/dev/null", O_RDWR);
        if (devnull >= 0) {
            dup2(devnull, STDIN_FILENO);
            dup2(devnull, STDOUT_FILENO);
            dup2(devnull, STDERR_FILENO);
            close(devnull);
        }

        execl(self_path, self_path, "run-monitor",
              "--interval", interval_str, NULL);
        /* If exec fails: */
        _exit(127);
    }

    /* Parent: wait 1 second then verify PID file was written */
    sleep(1);

    pid_t started = read_pid();
    if (started > 0 && is_pid_running(started)) {
        printf("kosu: monitor started (PID %d)\n", (int)started);
    } else {
        fprintf(stderr, "kosu: monitor failed to start\n");
        exit(1);
    }
}

/* ------------------------------------------------------------------ */
/* stop_monitor                                                         */
/* ------------------------------------------------------------------ */

void stop_monitor(void) {
    pid_t pid = read_pid();
    if (pid <= 0 || !is_pid_running(pid)) {
        printf("kosu: monitor is not running\n");
        return;
    }

    if (kill(pid, SIGTERM) != 0) {
        perror("kill");
        exit(1);
    }

    /* Wait up to 4 seconds (20 × 200ms) */
    for (int i = 0; i < 20; i++) {
        usleep(200000);
        if (!is_pid_running(pid)) {
            break;
        }
    }

    if (is_pid_running(pid)) {
        fprintf(stderr, "kosu: monitor (PID %d) did not stop in time\n",
                (int)pid);
    } else {
        printf("kosu: monitor stopped\n");
        remove_pid_file();
    }
}

/* ------------------------------------------------------------------ */
/* print_status                                                         */
/* ------------------------------------------------------------------ */

void print_status(void) {
    pid_t pid = read_pid();
    if (pid > 0 && is_pid_running(pid)) {
        printf("Status: running (PID %d)\n", (int)pid);
    } else {
        printf("Status: stopped\n");
    }

    char log_dir[1024];
    get_log_dir(log_dir, sizeof(log_dir));
    printf("Log dir: %s\n", log_dir);

    char latest[1024];
    get_latest_file(latest, sizeof(latest));
    printf("Latest sample: %s\n", latest);

    /* Print content of latest.json if it exists */
    FILE *fp = fopen(latest, "r");
    if (fp) {
        printf("---\n");
        char line[4096];
        while (fgets(line, sizeof(line), fp)) {
            fputs(line, stdout);
        }
        fclose(fp);
    }
}
