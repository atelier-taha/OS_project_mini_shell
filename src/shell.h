#ifndef SHELL_H
#define SHELL_H

#include <sys/types.h>   /* pid_t */
#include <pthread.h>     /* pthread_mutex_t, pthread_t */
#include <semaphore.h>   /* sem_t */

#define MAX_CMD_LEN   1024   /* longest input line, also job command text */
#define MAX_ARGS      64     /* max words in one command (incl. NULL) */
#define MAX_PIPELINE  16     /* max commands joined by '|' */
#define MAX_JOBS      64     /* size of the background job table */
#define MAX_HISTORY   100    /* how many past commands we remember */

/* A single command in a pipeline, e.g.  grep error < in.txt > out.txt */
typedef struct {
    char *argv[MAX_ARGS];   /* NULL-terminated argument array for execvp */
    char *input_file;       /* path after '<', or NULL */
    char *output_file;      /* path after '>' or '>>', or NULL */
    int   append;           /* 1 for '>>', 0 for '>' */
} Command;

/* A full parsed line: 1 or more commands joined by '|' */
typedef struct {
    Command cmds[MAX_PIPELINE];
    int num_cmds;           /* number of commands separated by '|' */
    int background;         /* 1 if line ended with '&', else 0 */
    int target_cpu;         /* >= 0 if 'cpu N ...', -1 = shell default */
} Pipeline;

/* One entry in the background job table */
typedef struct {
    int   job_id;
    pid_t pid;
    char  cmd_str[MAX_CMD_LEN];
    int   active;           /* 1 = running, 0 = finished/empty slot */
} Job;

/* --- Module A: Processes, Parser & Pipes (parser.c, executor.c) --- */
int  parse_line(char *line, Pipeline *pl);
void free_pipeline(Pipeline *pl);
int  execute_pipeline(const Pipeline *pl, const char *raw_cmd);

/* --- Module B: Redirection, Jobs & Synchronization --- */
int  apply_redirection(const Command *cmd);
int  jobs_init(void);
void jobs_cleanup(void);
int  jobs_add(pid_t pid, const char *cmd_str);
void jobs_notify_done(void);        /* signals the semaphore */

/* --- Module C: Affinity, History & Validation --- */
int  get_active_cpu(void);
void set_active_cpu(int cpu);
int  validate_cpu(int cpu);
int  pin_process_to_cpu(pid_t pid, int cpu);
void cmd_cpu_info(pid_t pid);       /* implements the 'cpus' built-in */
void history_add(const char *line);
void history_print(void);

#endif /* SHELL_H */
