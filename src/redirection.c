/* redirection.c - Module B: input (<) and output (>, >>) file redirection. */

#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include "shell.h"

/* Open 'path' with the given flags/mode and wire it onto target_fd
 * (STDIN_FILENO or STDOUT_FILENO). Returns 0 on success, -1 on error. */
static int redirect_fd(const char *path, int flags, mode_t mode, int target_fd)
{
    int fd;

    if (flags & O_CREAT)
        fd = open(path, flags, mode);
    else
        fd = open(path, flags);

    if (fd < 0) {
        fprintf(stderr, "minishell: %s: %s\n", path, strerror(errno));
        return -1;
    }

    if (fd != target_fd) {
        if (dup2(fd, target_fd) < 0) {
            perror("minishell: dup2");
            close(fd);
            return -1;
        }
        if (close(fd) < 0) {
            perror("minishell: close");
            return -1;
        }
    }

    return 0;
}

int apply_redirection(const Command *cmd)
{
    if (cmd == NULL)
        return -1;

    if (cmd->input_file != NULL) {
        if (redirect_fd(cmd->input_file, O_RDONLY, 0, STDIN_FILENO) != 0)
            return -1;
    }

    if (cmd->output_file != NULL) {
        int flags = O_WRONLY | O_CREAT | (cmd->append ? O_APPEND : O_TRUNC);
        if (redirect_fd(cmd->output_file, flags, 0644, STDOUT_FILENO) != 0)
            return -1;
    }

    return 0;
}
