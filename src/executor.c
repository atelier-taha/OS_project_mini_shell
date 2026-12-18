/* executor.c - Module A: run a Pipeline with fork(), pipe(), dup2(), execvp().
 *
 * Example:  ls | grep src | wc -l   has 3 commands and 2 pipes.
 *
 *   ls --pipe0--> grep --pipe1--> wc
 *   child 0 writes to pipe0, child 1 reads pipe0 and writes pipe1,
 *   child 2 reads pipe1. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <sys/sysinfo.h>
#include "shell.h"

/* close both ends of the first count pipes */
static void close_pipes(int pipes[][2], int count)
{
    int k;

    for (k = 0; k < count; k++) {
        close(pipes[k][0]);
        close(pipes[k][1]);
    }
}

/* wait for one child, retrying if a signal interrupts the wait.
 * Returns the raw status from waitpid, or -1 on error. */
static int wait_for(pid_t pid)
{
    int status;

    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            perror("minishell: waitpid");
            return -1;
        }
    }
    return status;
}

/* Turn a raw waitpid status into a normal exit code (and say so if the
 * program was killed by a signal). */
static int exit_code(int status)
{
    if (status < 0)
        return -1;
    if (WIFEXITED(status))
        return WEXITSTATUS(status);
    if (WIFSIGNALED(status)) {
        fprintf(stderr, "minishell: terminated by signal %d (%s)\n",
                WTERMSIG(status), strsignal(WTERMSIG(status)));
        return 128 + WTERMSIG(status);
    }
    return -1;
}

/* Runs inside the child process and never returns. */
static void run_child(const Pipeline *pl, int idx, int pipes[][2], int cpu)
{
    const Command *cmd = &pl->cmds[idx];
    int n = pl->num_cmds;

    signal(SIGINT, SIG_DFL);        /* the shell ignores Ctrl+C, programs must not */

    /* pin this child to its CPU before it becomes the real program */
    if (cpu >= 0 && pin_process_to_cpu(getpid(), cpu) != 0) {
        fprintf(stderr, "minishell: could not pin pid %d to CPU %d\n",
                (int)getpid(), cpu);
        _exit(1);
    }

    /* a background job must not steal the terminal's input: give its first
     * command an empty stdin unless the user wrote "< file" */
    if (pl->background && idx == 0 && cmd->input_file == NULL) {
        int fd = open("/dev/null", O_RDONLY);

        if (fd < 0 || dup2(fd, STDIN_FILENO) < 0) {
            perror("minishell: /dev/null");
            _exit(1);
        }
        close(fd);
    }

    /* connect stdin to the previous pipe, stdout to the next pipe */
    if (idx > 0 && dup2(pipes[idx - 1][0], STDIN_FILENO) < 0) {
        perror("minishell: dup2");
        _exit(1);
    }
    if (idx < n - 1 && dup2(pipes[idx][1], STDOUT_FILENO) < 0) {
        perror("minishell: dup2");
        _exit(1);
    }
    /* the copies on 0 and 1 are enough: close every original pipe fd,
     * otherwise readers never see end-of-file */
    close_pipes(pipes, n - 1);

    /* < and > come after the pipes so  "cmd > file"  overrides the pipe */
    if (apply_redirection(cmd) != 0)
        _exit(1);

    execvp(cmd->argv[0], cmd->argv);

    /* only reached if execvp failed */
    if (errno == ENOENT)
        fprintf(stderr, "minishell: %s: command not found\n", cmd->argv[0]);
    else
        fprintf(stderr, "minishell: %s: %s\n", cmd->argv[0], strerror(errno));
    _exit(127);
}

int execute_pipeline(const Pipeline *pl, const char *raw_cmd)
{
    int n = pl->num_cmds;
    int pipes[MAX_PIPELINE - 1][2];
    pid_t pids[MAX_PIPELINE];
    int i, forked = 0, failed = 0, last_status = 0;

    /* "cpu N cmd" wins; otherwise use the shell's active CPU (-1 = none) */
    int cpu = (pl->target_cpu >= 0) ? pl->target_cpu : get_active_cpu();

    if (pl->target_cpu >= 0 && validate_cpu(pl->target_cpu) != 0) {
        fprintf(stderr, "minishell: cpu: %d is not valid (use 0 to %d)\n",
                pl->target_cpu, get_nprocs() - 1);
        return -1;
    }

    /* create all n-1 pipes before forking, so every child inherits them */
    for (i = 0; i < n - 1; i++) {
        if (pipe(pipes[i]) < 0) {
            perror("minishell: pipe");
            close_pipes(pipes, i);  /* undo the ones already made */
            return -1;
        }
    }

    fflush(NULL);                   /* avoid duplicating buffered output */
    for (i = 0; i < n; i++) {
        pid_t pid = fork();

        if (pid < 0) {
            perror("minishell: fork");
            failed = 1;
            break;
        }
        if (pid == 0)
            run_child(pl, i, pipes, cpu);
        pids[forked++] = pid;
    }

    /* the parent must not keep the pipe ends open either */
    close_pipes(pipes, n - 1);

    /* background: do not wait. Give every child to the job table (Module B);
     * its monitor thread reaps them, so they do not become zombies. */
    if (pl->background && !failed) {
        for (i = 0; i < forked; i++) {
            printf("[background] pid %d started\n", pids[i]);
            if (jobs_add(pids[i], raw_cmd) != 0) {
                /* table full: wait here instead, so no zombie is left */
                fprintf(stderr, "minishell: job table full, waiting for pid %d\n",
                        pids[i]);
                exit_code(wait_for(pids[i]));
            }
        }
        return 0;
    }

    /* foreground: wait for every child so no zombie is left behind */
    for (i = 0; i < forked; i++) {
        int st = wait_for(pids[i]);

        if (i == forked - 1)
            last_status = exit_code(st);
    }
    return failed ? -1 : last_status;
}
