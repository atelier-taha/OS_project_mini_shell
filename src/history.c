/* history.c - Module C: command history storage and 'history' built-in.
 *
 * Uses a fixed-size circular buffer of MAX_HISTORY entries so memory is
 * bounded and the shell never overflows after 100+ commands. */

#include <stdio.h>
#include <string.h>
#include "shell.h"

static char history_buf[MAX_HISTORY][MAX_CMD_LEN];
static int  history_total = 0;  /* total commands recorded so far */

void history_add(const char *line)
{
    int slot;

    if (line == NULL || line[0] == '\0')
        return;

    slot = history_total % MAX_HISTORY;
    snprintf(history_buf[slot], MAX_CMD_LEN, "%s", line);
    history_total++;
}

void history_print(void)
{
    int count;
    int start;
    int i;

    if (history_total == 0) {
        printf("(history is empty)\n");
        return;
    }

    count = (history_total < MAX_HISTORY) ? history_total : MAX_HISTORY;
    start = history_total - count;

    for (i = 0; i < count; i++) {
        int idx = (start + i) % MAX_HISTORY;
        printf("%4d  %s\n", start + i + 1, history_buf[idx]);
    }
}
