/* affinity.c - Module C: CPU affinity, validation, and 'cpu' / 'cpus' helpers. */

#include <stdio.h>
#include <errno.h>
#include <unistd.h>
#include <sched.h>
#include <sys/sysinfo.h>
#include "shell.h"

/* -1 means no default CPU is pinned; >= 0 means commands pin to this core */
static int active_cpu = -1;

int get_active_cpu(void)
{
    return active_cpu;
}

void set_active_cpu(int cpu)
{
    if (cpu == -1 || validate_cpu(cpu) == 0)
        active_cpu = cpu;
}

int validate_cpu(int cpu)
{
    int total = get_nprocs();

    if (cpu < 0 || cpu >= total)
        return -1;
    return 0;
}

int pin_process_to_cpu(pid_t pid, int cpu)
{
    cpu_set_t set;

    if (validate_cpu(cpu) != 0) {
        errno = EINVAL;
        return -1;
    }

    CPU_ZERO(&set);
    CPU_SET(cpu, &set);

    if (sched_setaffinity(pid, sizeof(set), &set) != 0) {
        perror("minishell: sched_setaffinity");
        return -1;
    }
    return 0;
}

void cmd_cpu_info(pid_t pid)
{
    cpu_set_t set;
    int total = get_nprocs();
    int cur = sched_getcpu();
    int i, first = 1;

    CPU_ZERO(&set);
    if (sched_getaffinity(pid, sizeof(set), &set) != 0) {
        perror("minishell: sched_getaffinity");
        return;
    }

    printf("Total CPUs available : %d (0 to %d)\n", total, total - 1);
    if (cur >= 0)
        printf("Currently running on : CPU %d\n", cur);
    else
        perror("minishell: sched_getcpu");

    if (active_cpu >= 0)
        printf("Shell active CPU     : %d\n", active_cpu);
    else
        printf("Shell active CPU     : none (OS scheduler default)\n");

    printf("Affinity mask (pid %d): [", (int)pid);
    for (i = 0; i < total; i++) {
        if (CPU_ISSET(i, &set)) {
            printf("%s%d", first ? "" : ", ", i);
            first = 0;
        }
    }
    printf("]\n");
}

