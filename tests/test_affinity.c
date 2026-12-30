/* test_affinity.c - Module C unit test: CPU validation, pinning, and info.
 * Compile & run:
 *   gcc -Wall -Wextra -pthread -D_GNU_SOURCE -Isrc tests/test_affinity.c src/affinity.c -o bin/test_affinity && ./bin/test_affinity */

#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <unistd.h>
#include <sched.h>
#include <sys/wait.h>
#include <sys/sysinfo.h>
#include "shell.h"

static int passed = 0;

static void check(const char *name, int cond)
{
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", name);
        exit(1);
    }
    printf("PASS: %s\n", name);
    passed++;
}

int main(void)
{
    int nprocs = get_nprocs();
    int cpu;

    printf("Host reports %d CPU(s)\n", nprocs);
    check("get_nprocs() >= 1", nprocs >= 1);

    /* 1. Validation tests */
    check("validate_cpu(0) == 0", validate_cpu(0) == 0);
    check("validate_cpu(nprocs - 1) == 0", validate_cpu(nprocs - 1) == 0);
    check("validate_cpu(-1) == -1", validate_cpu(-1) == -1);
    check("validate_cpu(nprocs) == -1", validate_cpu(nprocs) == -1);
    check("validate_cpu(9999) == -1", validate_cpu(9999) == -1);

    /* 2. Active CPU state tests */
    check("initial active_cpu == -1", get_active_cpu() == -1);
    set_active_cpu(0);
    check("set_active_cpu(0)", get_active_cpu() == 0);
    set_active_cpu(9999);
    check("set_active_cpu(invalid) ignored", get_active_cpu() == 0);
    set_active_cpu(-1);
    check("set_active_cpu(-1) resets", get_active_cpu() == -1);

    /* 3. Invalid pin request */
    check("pin_process_to_cpu(self, -1) fails",
          pin_process_to_cpu(getpid(), -1) == -1);
    check("pin_process_to_cpu(self, nprocs) fails",
          pin_process_to_cpu(getpid(), nprocs) == -1);

    /* 4. Fork a child per CPU, pin it, and verify sched_getcpu() */
    for (cpu = 0; cpu < nprocs; cpu++) {
        pid_t pid = fork();
        int status;

        assert(pid >= 0);
        if (pid == 0) {
            cpu_set_t mask;
            int actual;

            if (pin_process_to_cpu(getpid(), cpu) != 0)
                _exit(2);

            actual = sched_getcpu();
            CPU_ZERO(&mask);
            if (sched_getaffinity(getpid(), sizeof(mask), &mask) != 0)
                _exit(3);

            printf("  child pid %d pinned to CPU %d (sched_getcpu=%d)\n",
                   (int)getpid(), cpu, actual);

            if (actual != cpu || !CPU_ISSET(cpu, &mask))
                _exit(4);
            _exit(0);
        }

        assert(waitpid(pid, &status, 0) == pid);
        check("forked child pinned and verified on target CPU",
              WIFEXITED(status) && WEXITSTATUS(status) == 0);
    }

    /* 5. Smoke-test cmd_cpu_info() */
    printf("\n--- cmd_cpu_info(self) ---\n");
    cmd_cpu_info(getpid());

    printf("\nAll %d affinity checks passed.\n", passed);
    return 0;
}
