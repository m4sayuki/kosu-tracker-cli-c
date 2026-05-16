#ifndef MONITOR_H
#define MONITOR_H

#include <sys/types.h>

/* Run the sample loop (internal, called via run-monitor subcommand). */
void monitor_loop(int interval_seconds);

/* Fork+exec self with run-monitor. */
void start_monitor(int interval_seconds);

/* Send SIGTERM to the monitored process. */
void stop_monitor(void);

/* Read PID from PID file; returns -1 if not present or invalid. */
pid_t read_pid(void);

/* Returns 1 if the process is running, 0 otherwise. */
int is_pid_running(pid_t pid);

/* Print current status (running/stopped, latest sample, etc.). */
void print_status(void);

#endif /* MONITOR_H */
