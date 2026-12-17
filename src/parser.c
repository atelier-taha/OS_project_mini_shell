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
