# Mini Shell with Pipes, Redirection and CPU Pinning

Course: CSCS3551 - Operating Systems (Lab), University of Central Punjab

A multi-process, multi-threaded Linux shell written in C.

## Build and run (Ubuntu / WSL)

```bash
make          # builds bin/minishell with gcc -Wall -Wextra -pthread
make run      # build and start the shell
make nosync   # build with -DNO_SYNC (race-condition demo)
make clean    # remove build output
```

## Features (planned)

- Built-ins: `cd`, `exit`, `history`, `cpu N [cmd]`, `cpus`
- Pipelines with 3+ commands, and `<`, `>`, `>>` redirection
- Background jobs with `&`, tracked by a monitor thread (mutex + semaphore)
- CPU pinning with `sched_setaffinity`

## Layout

| Path | Purpose |
|------|---------|
| `src/shell.h` | Shared structs and prototypes |
| `src/main.c`, `parser.c`, `executor.c` | Module A: REPL, parser, fork/pipe/exec |
| `src/redirection.c`, `jobs.c` | Module B: redirection, job table, monitor thread |
| `src/affinity.c`, `history.c` | Module C: CPU pinning, history |
| `tests/` | Test plan, unit tests, stress test |

## Team

| Member | Module |
|--------|--------|
| Member 1 | A: Processes, Parser, IPC |
| Member 2 | B: Redirection, Threads, Sync |
| Member 3 | C: Affinity, Built-ins, Testing |
