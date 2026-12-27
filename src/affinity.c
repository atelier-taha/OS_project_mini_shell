/* affinity.c - Module C: CPU affinity, validation, and 'cpu' / 'cpus' helpers. */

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
