/* jobs.c - Module B: background job table, mutex, semaphore, and monitor thread. */

#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>
#include <sched.h>
#include <sys/wait.h>
#include "shell.h"

static Job jobs[MAX_JOBS];
static int next_job_id = 1;
static int monitor_stop = 0;
static int monitor_running = 0;
static pthread_t monitor_tid;

#ifndef NO_SYNC
static pthread_mutex_t job_mutex;
static sem_t job_sem;
#endif

static void lock_jobs(void)
{
#ifndef NO_SYNC
    pthread_mutex_lock(&job_mutex);
#endif
}

static void unlock_jobs(void)
{
#ifndef NO_SYNC
    pthread_mutex_unlock(&job_mutex);
#endif
}

/* Called by OS when any child process finishes; wakes up the monitor thread. */
static void sigchld_handler(int sig)
{
    (void)sig;
    jobs_notify_done();
}

/* Background thread: sleeps on semaphore, then reaps finished background jobs. */
static void *monitor_loop(void *arg)
{
    (void)arg;

    while (!monitor_stop) {
#ifndef NO_SYNC
        /* Sleep until a job is added, a child exits, or cleanup wakes us. */
        if (sem_wait(&job_sem) != 0) {
            if (errno == EINTR)
                continue;
            perror("minishell: sem_wait");
            break;
        }
#else
        sched_yield();
#endif
        lock_jobs();
        for (int i = 0; i < MAX_JOBS; i++) {
            int status;
            pid_t done;

            if (!jobs[i].active)
                continue;

            /* WNOHANG checks without blocking; specific PID avoids stealing foreground jobs. */
            done = waitpid(jobs[i].pid, &status, WNOHANG);
            if (done == jobs[i].pid) {
                int code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
                jobs[i].active = 0;
                printf("\n[job %d] pid %d done (exit=%d, tid=%lu, cpu=%d): %s\n",
                       jobs[i].job_id, (int)jobs[i].pid, code,
                       (unsigned long)pthread_self(), sched_getcpu(),
                       jobs[i].cmd_str);
                fflush(stdout);
            } else if (done < 0 && errno == ECHILD) {
                jobs[i].active = 0;
            }
        }
        unlock_jobs();
    }

    return NULL;
}

int jobs_init(void)
{
    memset(jobs, 0, sizeof(jobs));
    next_job_id = 1;
    monitor_stop = 0;
    monitor_running = 0;

#ifndef NO_SYNC
    if (pthread_mutex_init(&job_mutex, NULL) != 0) {
        perror("minishell: pthread_mutex_init");
        return -1;
    }
    if (sem_init(&job_sem, 0, 0) != 0) {
        perror("minishell: sem_init");
        pthread_mutex_destroy(&job_mutex);
        return -1;
    }
#endif

    if (signal(SIGCHLD, sigchld_handler) == SIG_ERR) {
        perror("minishell: signal(SIGCHLD)");
        return -1;
    }

    if (pthread_create(&monitor_tid, NULL, monitor_loop, NULL) != 0) {
        perror("minishell: pthread_create");
        return -1;
    }

    monitor_running = 1;
    return 0;
}

int jobs_add(pid_t pid, const char *cmd_str)
{
    int added = -1;

    lock_jobs();
    for (int i = 0; i < MAX_JOBS; i++) {
        if (!jobs[i].active) {
            jobs[i].job_id = next_job_id++;
            jobs[i].pid = pid;
            snprintf(jobs[i].cmd_str, sizeof(jobs[i].cmd_str), "%s",
                     cmd_str ? cmd_str : "");
            jobs[i].active = 1;
            added = 0;
            break;
        }
    }
    unlock_jobs();

    if (added == 0)
        jobs_notify_done();

    return added;
}

void jobs_notify_done(void)
{
#ifndef NO_SYNC
    sem_post(&job_sem);
#endif
}

void jobs_cleanup(void)
{
    monitor_stop = 1;
    jobs_notify_done();

    if (monitor_running) {
        if (pthread_join(monitor_tid, NULL) != 0)
            perror("minishell: pthread_join");
        monitor_running = 0;
    }

    /* Wait for any background jobs still running so no zombies are left. */
    lock_jobs();
    for (int i = 0; i < MAX_JOBS; i++) {
        int status;
        if (!jobs[i].active)
            continue;
        if (waitpid(jobs[i].pid, &status, 0) < 0 && errno != ECHILD)
            perror("minishell: waitpid");
        jobs[i].active = 0;
    }
    unlock_jobs();

#ifndef NO_SYNC
    if (sem_destroy(&job_sem) != 0)
        perror("minishell: sem_destroy");
    if (pthread_mutex_destroy(&job_mutex) != 0)
        perror("minishell: pthread_mutex_destroy");
#endif
}
