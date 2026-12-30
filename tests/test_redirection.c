/* test_redirection.c - Module B unit test for apply_redirection().
 * Tests <, >, >> and missing-file error handling using fork() + cat/echo.
 * Build: gcc -Wall -Wextra -Isrc tests/test_redirection.c src/redirection.c -o bin/test_redirection */

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include "shell.h"

#define OUT_FILE  "/tmp/minishell_test_out.txt"
#define COPY_FILE "/tmp/minishell_test_copy.txt"

/* Helper: read a small file into buf. Returns 0 on success, -1 on error. */
static int read_file(const char *path, char *buf, size_t size)
{
    FILE *fp = fopen(path, "r");
    size_t n;

    if (!fp)
        return -1;
    n = fread(buf, 1, size - 1, fp);
    buf[n] = '\0';
    fclose(fp);
    return 0;
}

/* Helper: fork a child, apply redirection, and exec cmd->argv.
 * Returns the child's exit code, or -1 on fork/wait error. */
static int run_redirected(const Command *cmd)
{
    pid_t pid = fork();
    int status;

    if (pid < 0)
        return -1;
    if (pid == 0) {
        if (apply_redirection(cmd) != 0)
            _exit(2);
        execvp(cmd->argv[0], cmd->argv);
        _exit(127);
    }
    if (waitpid(pid, &status, 0) < 0)
        return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

int main(void)
{
    char buf[256];
    int failed = 0;

    /* Test 1: '>' creates/overwrites output file */
    Command c1 = {
        .argv = { "echo", "hello", NULL },
        .input_file = NULL,
        .output_file = OUT_FILE,
        .append = 0
    };
    if (run_redirected(&c1) == 0 &&
        read_file(OUT_FILE, buf, sizeof(buf)) == 0 &&
        strcmp(buf, "hello\n") == 0) {
        printf("[PASS] Test 1: '>' output overwrite\n");
    } else {
        printf("[FAIL] Test 1: '>' output overwrite\n");
        failed++;
    }

    /* Test 2: '>>' appends to output file */
    Command c2 = {
        .argv = { "echo", "world", NULL },
        .input_file = NULL,
        .output_file = OUT_FILE,
        .append = 1
    };
    if (run_redirected(&c2) == 0 &&
        read_file(OUT_FILE, buf, sizeof(buf)) == 0 &&
        strcmp(buf, "hello\nworld\n") == 0) {
        printf("[PASS] Test 2: '>>' output append\n");
    } else {
        printf("[FAIL] Test 2: '>>' output append\n");
        failed++;
    }

    /* Test 3: '<' input and '>' output with cat */
    Command c3 = {
        .argv = { "cat", NULL },
        .input_file = OUT_FILE,
        .output_file = COPY_FILE,
        .append = 0
    };
    if (run_redirected(&c3) == 0 &&
        read_file(COPY_FILE, buf, sizeof(buf)) == 0 &&
        strcmp(buf, "hello\nworld\n") == 0) {
        printf("[PASS] Test 3: '<' input + '>' output with cat\n");
    } else {
        printf("[FAIL] Test 3: '<' input + '>' output with cat\n");
        failed++;
    }

    /* Test 4: missing input file returns error (exit code 2) */
    Command c4 = {
        .argv = { "cat", NULL },
        .input_file = "/tmp/minishell_does_not_exist_12345.txt",
        .output_file = NULL,
        .append = 0
    };
    if (run_redirected(&c4) == 2) {
        printf("[PASS] Test 4: missing input file handled cleanly\n");
    } else {
        printf("[FAIL] Test 4: missing input file handled cleanly\n");
        failed++;
    }

    remove(OUT_FILE);
    remove(COPY_FILE);

    printf("\n%d of 4 tests passed\n", 4 - failed);
    return failed != 0;
}
