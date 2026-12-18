/* main.c - Module A: the shell's REPL loop and its built-in commands. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>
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

    while (running) {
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
        if (rc != 0)                /* 1 = blank line, -1 = syntax error */
            continue;

        if (!run_builtin(&pl))
            execute_pipeline(&pl, line);
        free_pipeline(&pl);
    }
    return 0;
}
