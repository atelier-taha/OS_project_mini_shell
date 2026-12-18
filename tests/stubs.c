/* stubs.c - TEST ONLY. Simple stand-ins for Module B and Module C so that
 * Module A (main.c, parser.c, executor.c) can run on its own.
 * Never part of the real build: the Makefile only compiles files in src/.
 * Build with:  make shell-stub */

#include <stdio.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sched.h>
#include <sys/sysinfo.h>
#include "shell.h"

/* ---- Module B stand-ins ---- */

int apply_redirection(const Command *cmd)
{
    int fd;

    if (cmd->input_file != NULL) {
        fd = open(cmd->input_file, O_RDONLY);
        if (fd < 0 || dup2(fd, STDIN_FILENO) < 0) {
            perror(cmd->input_file);
            return -1;
        }
        close(fd);
    }
    if (cmd->output_file != NULL) {
        int flags = O_WRONLY | O_CREAT | (cmd->append ? O_APPEND : O_TRUNC);

        fd = open(cmd->output_file, flags, 0644);
        if (fd < 0 || dup2(fd, STDOUT_FILENO) < 0) {
            perror(cmd->output_file);
            return -1;
        }
        close(fd);
    }
    return 0;
}

int  jobs_init(void)                        { return 0; }
void jobs_cleanup(void)                     { }
int  jobs_add(pid_t pid, const char *cmd)   { (void)pid; (void)cmd; return 0; }
void jobs_notify_done(void)                 { }

/* ---- Module C stand-ins ---- */

static int active_cpu = -1;                 /* -1 = no CPU chosen */

int  get_active_cpu(void)       { return active_cpu; }
void set_active_cpu(int cpu)    { active_cpu = cpu; }

int validate_cpu(int cpu)       /* 0 = valid, -1 = invalid */
{
    return (cpu >= 0 && cpu < get_nprocs()) ? 0 : -1;
}

int pin_process_to_cpu(pid_t pid, int cpu)
{
    cpu_set_t set;

    CPU_ZERO(&set);
    CPU_SET(cpu, &set);
    return sched_setaffinity(pid, sizeof(set), &set);
}

void cmd_cpu_info(pid_t pid)
{
    printf("[stub] %d CPUs, asked about pid %d, shell on CPU %d\n",
           get_nprocs(), (int)pid, sched_getcpu());
}

#define STUB_HISTORY 100
static char hist[STUB_HISTORY][MAX_CMD_LEN];
static int  hist_count = 0;

void history_add(const char *line)
{
    if (hist_count < STUB_HISTORY)
        strcpy(hist[hist_count++], line);
}

void history_print(void)
{
    int i;

    for (i = 0; i < hist_count; i++)
        printf("%4d  %s\n", i + 1, hist[i]);
}
