/* jobs.c - Module B: background job table, mutex, POSIX semaphore, and
 * the job-monitor thread that reaps finished background children. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>
#include <sched.h>
#include <sys/wait.h>
#include "shell.h"

static Job jobs[MAX_JOBS];
static int next_job_id = 1;
static volatile sig_atomic_t monitor_stop = 0;
static pthread_t monitor_tid;
static int monitor_started = 0;

#ifndef NO_SYNC
static pthread_mutex_t job_mutex;
static sem_t job_sem;
#define LOCK()   pthread_mutex_lock(&job_mutex)
#define UNLOCK() pthread_mutex_unlock(&job_mutex)
#else
#define LOCK()   ((void)0)
#define UNLOCK() ((void)0)
#endif

/* SIGCHLD handler: wake the monitor thread whenever any child exits.
 * sem_post() is async-signal-safe per POSIX. */
static void sigchld_handler(int sig)
{
    (void)sig;
    jobs_notify_done();
}

/* Format and print completion info for a reaped background job. */
static void print_job_done(const Job *j, int status)
{
    unsigned long tid = (unsigned long)pthread_self();
    int cpu = sched_getcpu();

    if (WIFEXITED(status)) {
        printf("\n[job %d] pid %d finished (exit %d, tid=%lu, cpu=%d): %s\n",
               j->job_id, (int)j->pid, WEXITSTATUS(status), tid, cpu,
               j->cmd_str);
    } else if (WIFSIGNALED(status)) {
        printf("\n[job %d] pid %d killed by signal %d (tid=%lu, cpu=%d): %s\n",
               j->job_id, (int)j->pid, WTERMSIG(status), tid, cpu,
               j->cmd_str);
    } else {
        printf("\n[job %d] pid %d ended (status=0x%x, tid=%lu, cpu=%d): %s\n",
               j->job_id, (int)j->pid, status, tid, cpu, j->cmd_str);
    }
    fflush(stdout);
}

/* Scan active background jobs and reap any that have exited (WNOHANG).
 * Uses each job's specific PID so foreground waitpid() in executor.c is
 * never interfered with. */
static void reap_finished_jobs(void)
{
    int i;

    LOCK();
    for (i = 0; i < MAX_JOBS; i++) {
        int status;
        pid_t res;

        if (!jobs[i].active)
            continue;

        res = waitpid(jobs[i].pid, &status, WNOHANG);
        if (res == jobs[i].pid) {
            jobs[i].active = 0;
            print_job_done(&jobs[i], status);
        } else if (res < 0) {
            if (errno == ECHILD)
                jobs[i].active = 0;
            else if (errno != EINTR)
                perror("minishell: waitpid");
        }
    }
    UNLOCK();
}

static void *job_monitor_thread(void *arg)
{
    (void)arg;

    while (1) {
#ifndef NO_SYNC
        while (sem_wait(&job_sem) != 0) {
            if (errno != EINTR) {
                perror("minishell: sem_wait");
                return NULL;
            }
        }
#else
        sched_yield();
#endif
        reap_finished_jobs();

        if (monitor_stop)
            break;
    }

    return NULL;
}

int jobs_init(void)
{
    struct sigaction sa;

    memset(jobs, 0, sizeof(jobs));
    next_job_id = 1;
    monitor_stop = 0;
    monitor_started = 0;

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

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = sigchld_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    if (sigaction(SIGCHLD, &sa, NULL) != 0) {
        perror("minishell: sigaction(SIGCHLD)");
#ifndef NO_SYNC
        sem_destroy(&job_sem);
        pthread_mutex_destroy(&job_mutex);
#endif
        return -1;
    }

    if (pthread_create(&monitor_tid, NULL, job_monitor_thread, NULL) != 0) {
        perror("minishell: pthread_create");
#ifndef NO_SYNC
        sem_destroy(&job_sem);
        pthread_mutex_destroy(&job_mutex);
#endif
        return -1;
    }

    monitor_started = 1;
    return 0;
}

int jobs_add(pid_t pid, const char *cmd_str)
{
    int i, added = -1;

    LOCK();
    for (i = 0; i < MAX_JOBS; i++) {
        if (!jobs[i].active) {
            jobs[i].job_id = next_job_id++;
            jobs[i].pid = pid;
            if (cmd_str != NULL) {
                snprintf(jobs[i].cmd_str, sizeof(jobs[i].cmd_str), "%s",
                         cmd_str);
            } else {
                jobs[i].cmd_str[0] = '\0';
            }
            jobs[i].active = 1;
            added = 0;
            break;
        }
    }
    UNLOCK();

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
    int i;

    monitor_stop = 1;
    jobs_notify_done();

    if (monitor_started) {
        if (pthread_join(monitor_tid, NULL) != 0)
            perror("minishell: pthread_join");
        monitor_started = 0;
    }

    /* Wait for any background jobs still running so zero zombies remain. */
    LOCK();
    for (i = 0; i < MAX_JOBS; i++) {
        int status;

        if (!jobs[i].active)
            continue;

        while (waitpid(jobs[i].pid, &status, 0) < 0) {
            if (errno != EINTR) {
                perror("minishell: waitpid");
                break;
            }
        }
        jobs[i].active = 0;
    }
    UNLOCK();

#ifndef NO_SYNC
    if (sem_destroy(&job_sem) != 0)
        perror("minishell: sem_destroy");
    if (pthread_mutex_destroy(&job_mutex) != 0)
        perror("minishell: pthread_mutex_destroy");
#endif
}
