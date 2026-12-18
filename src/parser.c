/* parser.c - Module A: tokenizer and parser.
 * Turns a text line such as  "cat a.txt | sort > out.txt &"
 * into a Pipeline struct that executor.c can run. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "shell.h"

#define MAX_TOKENS MAX_CMD_LEN   /* a line has at most this many tokens */

static int is_space(char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

/* characters that are always their own token: | < > & */
static int is_op_char(char c)
{
    return c == '|' || c == '<' || c == '>' || c == '&';
}

/* free the first n tokens (each one was malloc'ed by strndup) */
static void free_tokens(char *tokens[], int n)
{
    int i;
    for (i = 0; i < n; i++)
        free(tokens[i]);
}

/* Split line into tokens. Words end at a space or an operator char.
 * ">>" is one token. Returns the token count, or -1 on error.
 * The caller owns the returned strings and must free them. */
int tokenize(const char *line, char *tokens[], int max)
{
    int n = 0;
    const char *p = line;

    while (*p != '\0') {
        const char *start;

        if (is_space(*p)) {          /* skip whitespace between tokens */
            p++;
            continue;
        }

        start = p;
        if (*p == '>' && p[1] == '>')
            p += 2;                  /* the two-char operator ">>" */
        else if (is_op_char(*p))
            p++;                     /* a one-char operator */
        else
            while (*p != '\0' && !is_space(*p) && !is_op_char(*p))
                p++;                 /* an ordinary word */

        if (n >= max) {
            fprintf(stderr, "minishell: too many tokens in one line\n");
            free_tokens(tokens, n);
            return -1;
        }
        tokens[n] = strndup(start, (size_t)(p - start));
        if (tokens[n] == NULL) {
            perror("minishell: strndup");
            free_tokens(tokens, n);
            return -1;
        }
        n++;
    }
    return n;
}

/* ---------------- parser ---------------- */

static int is_operator(const char *t)
{
    return strcmp(t, "|") == 0 || strcmp(t, "<") == 0 ||
           strcmp(t, ">") == 0 || strcmp(t, ">>") == 0 ||
           strcmp(t, "&") == 0;
}

/* a valid CPU number is 1 to 6 digits, so "-1" and "abc" are rejected */
static int is_cpu_number(const char *s)
{
    size_t i, len = strlen(s);

    if (len == 0 || len > 6)
        return 0;
    for (i = 0; i < len; i++)
        if (s[i] < '0' || s[i] > '9')
            return 0;
    return 1;
}

/* Free everything parse_line allocated, then reset the struct.
 * Safe to call twice: freed pointers are wiped by the memset. */
void free_pipeline(Pipeline *pl)
{
    int i, j;

    for (i = 0; i < pl->num_cmds; i++) {
        for (j = 0; j < MAX_ARGS && pl->cmds[i].argv[j] != NULL; j++)
            free(pl->cmds[i].argv[j]);
        free(pl->cmds[i].input_file);
        free(pl->cmds[i].output_file);
    }
    memset(pl, 0, sizeof(*pl));
    pl->target_cpu = -1;
}

/* Parse one line into *pl.
 * Returns 0 = ok, 1 = empty line (nothing to run), -1 = error
 * (a message has already been printed). */
int parse_line(char *line, Pipeline *pl)
{
    char *tokens[MAX_TOKENS];
    int n, i = 0, argc = 0;
    Command *cur;

    memset(pl, 0, sizeof(*pl));
    pl->target_cpu = -1;

    n = tokenize(line, tokens, MAX_TOKENS);
    if (n < 0)
        return -1;
    if (n == 0)
        return 1;

    pl->num_cmds = 1;
    cur = &pl->cmds[0];

    /* "cpu N command ..." : remember N, then parse the rest normally.
     * "cpu N" alone has no command, so it stays a built-in for main.c. */
    if (n >= 3 && strcmp(tokens[0], "cpu") == 0 && !is_operator(tokens[2])) {
        if (!is_cpu_number(tokens[1])) {
            fprintf(stderr, "minishell: cpu: '%s' is not a valid CPU number\n",
                    tokens[1]);
            goto fail;
        }
        pl->target_cpu = atoi(tokens[1]);
        free(tokens[0]);
        free(tokens[1]);
        tokens[0] = tokens[1] = NULL;
        i = 2;
    }

    for (; i < n; i++) {
        char *t = tokens[i];

        if (strcmp(t, "|") == 0) {
            if (argc == 0) {
                fprintf(stderr, "minishell: syntax error: missing command before '|'\n");
                goto fail;
            }
            if (pl->num_cmds >= MAX_PIPELINE) {
                fprintf(stderr, "minishell: too many commands in pipeline (max %d)\n",
                        MAX_PIPELINE);
                goto fail;
            }
            cur = &pl->cmds[pl->num_cmds++];   /* start the next command */
            argc = 0;
        } else if (strcmp(t, "<") == 0 || strcmp(t, ">") == 0 ||
                   strcmp(t, ">>") == 0) {
            if (i + 1 >= n || is_operator(tokens[i + 1])) {
                fprintf(stderr, "minishell: syntax error: expected a filename after '%s'\n", t);
                goto fail;
            }
            if (t[0] == '<') {
                if (cur->input_file != NULL) {
                    fprintf(stderr, "minishell: syntax error: more than one '<'\n");
                    goto fail;
                }
                cur->input_file = tokens[++i];     /* take ownership */
            } else {
                if (cur->output_file != NULL) {
                    fprintf(stderr, "minishell: syntax error: more than one output redirection\n");
                    goto fail;
                }
                cur->append = (t[1] == '>');
                cur->output_file = tokens[++i];
            }
            tokens[i] = NULL;                      /* no longer ours to free */
        } else if (strcmp(t, "&") == 0) {
            if (i != n - 1) {
                fprintf(stderr, "minishell: syntax error: '&' must be at the end of the line\n");
                goto fail;
            }
            pl->background = 1;
        } else {                                   /* an ordinary word */
            if (argc >= MAX_ARGS - 1) {            /* keep room for NULL */
                fprintf(stderr, "minishell: too many arguments (max %d)\n",
                        MAX_ARGS - 1);
                goto fail;
            }
            cur->argv[argc++] = t;                 /* take ownership */
            tokens[i] = NULL;
        }
    }

    if (argc == 0) {                               /* last command is empty */
        if (pl->num_cmds > 1)
            fprintf(stderr, "minishell: syntax error: missing command after '|'\n");
        else
            fprintf(stderr, "minishell: syntax error: missing command\n");
        goto fail;
    }

    free_tokens(tokens, n);    /* frees only operators; words were set to NULL */
    return 0;

fail:
    free_tokens(tokens, n);
    free_pipeline(pl);
    return -1;
}
