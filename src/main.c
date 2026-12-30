/* main.c - Module A: the shell's REPL loop and its built-in commands. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>
#include <limits.h>
#include <sched.h>
#include <sys/sysinfo.h>
#include "shell.h"

static int running = 1;     /* the REPL loop stops when this becomes 0 */

/* cd <dir> : change the shell's own working directory */
static void builtin_cd(char *const argv[])
{
    if (argv[1] == NULL) {
        fprintf(stderr, "cd: missing directory (usage: cd <dir>)\n");
        return;
    }
    if (argv[2] != NULL) {
        fprintf(stderr, "cd: too many arguments\n");
        return;
    }
    if (chdir(argv[1]) != 0)
        fprintf(stderr, "cd: %s: %s\n", argv[1], strerror(errno));
}

/* cpu <N> : make N the shell's active CPU. The shell pins itself to N and
 * every program started later inherits (and is pinned to) it. */
static void builtin_cpu(char *const argv[])
{
    char *end;
    long n;
    int cpu;

    if (argv[1] == NULL || argv[2] != NULL) {
        fprintf(stderr, "usage: cpu <N>   or   cpu <N> <command> [args...]\n");
        return;
    }
    n = strtol(argv[1], &end, 10);
    if (end == argv[1] || *end != '\0') {
        fprintf(stderr, "cpu: '%s' is not a number\n", argv[1]);
        return;
    }
    if (n < 0 || n > INT_MAX || validate_cpu((int)n) != 0) {
        fprintf(stderr, "cpu: %s is not valid (use 0 to %d)\n",
                argv[1], get_nprocs() - 1);
        return;
    }
    cpu = (int)n;
    if (pin_process_to_cpu(getpid(), cpu) != 0) {
        fprintf(stderr, "cpu: could not pin the shell to CPU %d\n", cpu);
        return;
    }
    set_active_cpu(cpu);
    printf("shell (pid %d) is now pinned to CPU %d (running on CPU %d)\n",
           (int)getpid(), cpu, sched_getcpu());
}

/* cpus [pid] : show CPU count and the affinity of the shell or a given pid */
static void builtin_cpus(char *const argv[])
{
    char *end;
    long pid;

    if (argv[1] == NULL) {
        cmd_cpu_info(getpid());
        return;
    }
    if (argv[2] != NULL) {
        fprintf(stderr, "usage: cpus [pid]\n");
        return;
    }
    pid = strtol(argv[1], &end, 10);
    if (end == argv[1] || *end != '\0' || pid <= 0 || pid > INT_MAX) {
        fprintf(stderr, "cpus: '%s' is not a valid pid\n", argv[1]);
        return;
    }
    cmd_cpu_info((pid_t)pid);
}

/* Run a built-in if the line is one. Returns 1 if it was handled here,
 * 0 if it must be run as an external program.
 * Built-ins only count when they are a single command (no pipe). */
static int run_builtin(const Pipeline *pl)
{
    char *const *argv = pl->cmds[0].argv;

    if (pl->num_cmds != 1 || pl->target_cpu >= 0)
        return 0;

    if (strcmp(argv[0], "exit") == 0) {
        running = 0;
        return 1;
    }
    if (strcmp(argv[0], "cd") == 0) {
        builtin_cd(argv);
        return 1;
    }
    if (strcmp(argv[0], "history") == 0) {
        history_print();
        return 1;
    }
    if (strcmp(argv[0], "cpu") == 0) {
        builtin_cpu(argv);
        return 1;
    }
    if (strcmp(argv[0], "cpus") == 0) {
        builtin_cpus(argv);
        return 1;
    }
    return 0;
}

int main(void)
{
    char line[MAX_CMD_LEN];
    Pipeline pl;
    int rc;

    /* Ctrl+C must not kill the shell itself (children reset this to default) */
    if (signal(SIGINT, SIG_IGN) == SIG_ERR)
        perror("minishell: signal");

    if (jobs_init() != 0) {         /* starts the job-monitor thread (Module B) */
        fprintf(stderr, "minishell: could not start the job monitor\n");
        return 1;
    }

    while (running) {
        char cwd[PATH_MAX];

        if (getcwd(cwd, sizeof(cwd)) != NULL)
            printf("minishell:%s> ", cwd);
        else
            printf("minishell> ");
        fflush(stdout);

        if (fgets(line, sizeof(line), stdin) == NULL) {   /* Ctrl+D */
            printf("\n");
            break;
        }
        if (strchr(line, '\n') == NULL && !feof(stdin)) { /* line too long */
            int c;
            fprintf(stderr, "minishell: line too long (max %d characters)\n",
                    MAX_CMD_LEN - 1);
            while ((c = getchar()) != '\n' && c != EOF) {
                /* throw away the rest of the long line */
            }
            continue;
        }
        line[strcspn(line, "\n")] = '\0';                 /* remove newline */

        rc = parse_line(line, &pl);
        if (rc == 1)                /* blank line: nothing to do */
            continue;
        history_add(line);          /* remember every non-empty line */
        if (rc < 0)                 /* syntax error: parser already printed it */
            continue;

        if (!run_builtin(&pl))
            execute_pipeline(&pl, line);
        free_pipeline(&pl);
    }

    jobs_cleanup();                 /* wait for background jobs, stop the thread */
    return 0;
}
