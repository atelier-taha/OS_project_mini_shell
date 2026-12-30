/* test_jobs.c - Module B unit test for jobs.c (monitor thread + no-sync demo).
 *
 * Normal build (with mutex + semaphore):
 *   gcc -Wall -Wextra -pthread -D_GNU_SOURCE -Isrc tests/test_jobs.c src/jobs.c -o bin/test_jobs
 *
 * No-sync build (race-condition demo, mutex/semaphore disabled):
 *   gcc -Wall -Wextra -pthread -D_GNU_SOURCE -DNO_SYNC -Isrc tests/test_jobs.c src/jobs.c -o bin/test_jobs_nosync
 */

#include <stdio.h>
#include <errno.h>
#include <unistd.h>
#include <sys/wait.h>
#include "shell.h"

#ifdef NO_SYNC
/* Worker thread for the -DNO_SYNC demo: rapidly adds jobs without a mutex. */
static void *race_worker(void *arg)
{
    (void)arg;
    for (int i = 0; i < 10; i++) {
        pid_t pid = fork();
        if (pid == 0)
            _exit(0);
        if (pid > 0)
            jobs_add(pid, "quick_child &");
    }
    return NULL;
}
#else
/* Helper: fork a child that runs "sleep <sec>" and exits. */
static pid_t spawn_sleep(const char *sec)
{
    pid_t pid = fork();

    if (pid == 0) {
        char *argv[] = { "sleep", (char *)sec, NULL };
        execvp("sleep", argv);
        _exit(127);
    }
    return pid;
}

/* Helper: return 1 if pid is already reaped (no zombie), 0 if still around. */
static int is_reaped(pid_t pid)
{
    int status;
    pid_t r = waitpid(pid, &status, WNOHANG);
    return (r < 0 && errno == ECHILD);
}
#endif

int main(void)
{
    if (jobs_init() != 0) {
        printf("[FAIL] jobs_init() failed\n");
        return 1;
    }

#ifdef NO_SYNC
    printf("=== Running NO_SYNC race-condition demo (mutex & semaphore disabled) ===\n");
    {
        pthread_t t1, t2;
        pthread_create(&t1, NULL, race_worker, NULL);
        pthread_create(&t2, NULL, race_worker, NULL);
        pthread_join(t1, NULL);
        pthread_join(t2, NULL);
        sleep(1);
        jobs_cleanup();
        printf("NO_SYNC demo finished (watch for duplicate/skipped job IDs or missed reaps).\n");
    }
    return 0;
#else
    int failed = 0;

    /* Test 1: 3 background sleep jobs are reaped automatically by the monitor thread */
    pid_t pids[3];
    for (int i = 0; i < 3; i++) {
        pids[i] = spawn_sleep("1");
        if (pids[i] < 0 || jobs_add(pids[i], "sleep 1 &") != 0) {
            printf("[FAIL] Test 1: could not start/add sleep job %d\n", i);
            failed++;
        }
    }

    /* Wait up to 3 seconds (sleep() can return early on SIGCHLD, so loop) */
    int reaped_count = 0;
    for (int attempt = 0; attempt < 30; attempt++) {
        reaped_count = 0;
        for (int i = 0; i < 3; i++) {
            if (is_reaped(pids[i]))
                reaped_count++;
        }
        if (reaped_count == 3)
            break;
        usleep(100000); /* 100 ms */
    }

    if (reaped_count == 3) {
        printf("[PASS] Test 1: monitor thread reaped all 3 background jobs (0 zombies)\n");
    } else {
        printf("[FAIL] Test 1: only %d/3 jobs were reaped\n", reaped_count);
        failed++;
    }

    /* Test 2: jobs_cleanup() waits for a still-running job before exiting */
    pid_t long_pid = spawn_sleep("1");
    if (long_pid < 0 || jobs_add(long_pid, "sleep 1 &") != 0) {
        printf("[FAIL] Test 2: could not start/add sleep 1 job\n");
        failed++;
    }

    jobs_cleanup();

    if (is_reaped(long_pid)) {
        printf("[PASS] Test 2: jobs_cleanup() reaped running job cleanly (0 zombies)\n");
    } else {
        printf("[FAIL] Test 2: running job was not reaped by jobs_cleanup()\n");
        failed++;
    }

    printf("\n%d of 2 tests passed\n", 2 - failed);
    return failed != 0;
#endif
}
