/* test_parser.c - Module A unit test for parse_line().
 * Needs only parser.c. Build and run with:  make test-parser */

#include <stdio.h>
#include <string.h>
#include "shell.h"

/* each case: input line and the return code we expect */
struct test_case {
    const char *line;
    int expected;       /* 0 ok, 1 empty, -1 syntax error */
};

static const struct test_case cases[] = {
    { "ls",                                  0 },
    { "ls -la | grep src | wc -l",           0 },
    { "cat input.txt | grep error | sort > out.txt", 0 },
    { "sort < in.txt >> out.txt",            0 },
    { "ls|wc>out",                           0 },   /* no spaces */
    { "sleep 3 &",                           0 },
    { "cpu 2 ls -l",                         0 },
    { "cpu 2",                               0 },   /* built-in, no command */
    { "",                                    1 },
    { "   ",                                 1 },
    { "ls |",                                -1 },  /* trailing pipe */
    { "| ls",                                -1 },
    { "ls | | wc",                           -1 },
    { "cat >",                               -1 },  /* missing filename */
    { "cat < > out",                         -1 },
    { "sleep 3 & ls",                        -1 },  /* & not at the end */
    { "&",                                   -1 },
    { "cpu abc ls",                          -1 },
    { "cpu -1 ls",                           -1 },
    { "cat > a > b",                         -1 },
};

static void dump(const Pipeline *pl)
{
    int i, j;

    for (i = 0; i < pl->num_cmds; i++) {
        printf("    cmd %d:", i);
        for (j = 0; pl->cmds[i].argv[j] != NULL; j++)
            printf(" [%s]", pl->cmds[i].argv[j]);
        if (pl->cmds[i].input_file)
            printf("  in=%s", pl->cmds[i].input_file);
        if (pl->cmds[i].output_file)
            printf("  out=%s%s", pl->cmds[i].output_file,
                   pl->cmds[i].append ? " (append)" : "");
        printf("\n");
    }
    printf("    background=%d target_cpu=%d\n", pl->background, pl->target_cpu);
}

int main(void)
{
    int i, failed = 0;
    int total = (int)(sizeof(cases) / sizeof(cases[0]));

    for (i = 0; i < total; i++) {
        char line[MAX_CMD_LEN];
        Pipeline pl;
        int rc;

        strcpy(line, cases[i].line);
        printf("\n> \"%s\"\n", line);
        rc = parse_line(line, &pl);
        if (rc == 0)
            dump(&pl);
        free_pipeline(&pl);
        if (rc != cases[i].expected) {
            printf("  FAIL: got %d, expected %d\n", rc, cases[i].expected);
            failed++;
        } else {
            printf("  ok (rc=%d)\n", rc);
        }
    }
    printf("\n%d of %d passed\n", total - failed, total);
    return failed != 0;
}
