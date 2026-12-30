# Mini Shell with Pipes, Redirection and CPU Pinning

Course: **CSCS3551 — Operating Systems (Lab)**, University of Central Punjab (FOIT)

A multi-process, multi-threaded Linux command-line shell written in C (`gcc -Wall -Wextra -pthread -D_GNU_SOURCE`, zero warnings).

## Build and Run (Ubuntu / WSL)

```bash
make          # builds bin/minishell with gcc -Wall -Wextra -pthread
make run      # build and start the shell
make nosync   # build with -DNO_SYNC (race-condition demo)
make clean    # remove build output
```

## Features

- **Built-ins:** `cd`, `exit`, `history`, `cpu N`, `cpu N <cmd>`, `cpus [pid]`
- **Dynamic Prompt:** displays the current working directory (`minishell:/path> `)
- **Pipelines & Redirection:** 3+ stage pipelines (`|`) combined with `<`, `>`, and `>>`
- **Background Jobs (`&`):** tracked in a `pthread_mutex_t`-protected job table, signaled via POSIX `sem_t` + `SIGCHLD`, and reaped by a monitor `pthread` (zero busy waiting, zero zombies)
- **CPU Affinity:** pins the shell or individual commands using `sched_setaffinity()`, validates core numbers dynamically via `get_nprocs()`, and reports active CPU/mask via `sched_getcpu()` and `sched_getaffinity()`

## Running Tests

```bash
make test-parser
gcc -Wall -Wextra -pthread -D_GNU_SOURCE -Isrc tests/test_affinity.c src/affinity.c -o bin/test_affinity && ./bin/test_affinity
gcc -Wall -Wextra -pthread -D_GNU_SOURCE -Isrc tests/test_redirection.c src/redirection.c -o bin/test_redirection && ./bin/test_redirection
gcc -Wall -Wextra -pthread -D_GNU_SOURCE -Isrc tests/test_jobs.c src/jobs.c -o bin/test_jobs && ./bin/test_jobs
./tests/stress_test.sh ./bin/minishell
```

## Screenshots & Demo Runs

### 1. Clean Build & Unit Tests
![Build and Unit Tests](screenshots/01_build_and_unit_tests.png)

### 2. Interactive Shell Demo (`cd`, `cpus`, `cpu`, Pipelines, Redirection, `&`, `history`)
![Interactive Shell Demo](screenshots/02_interactive_shell_demo.png)

### 3. Stress Test & `-DNO_SYNC` Build
![Stress Test and No-Sync Build](screenshots/03_stress_and_nosync.png)

## Layout

| Path | Purpose |
|------|---------|
| `src/shell.h` | Shared structs and function prototypes |
| `src/main.c`, `parser.c`, `executor.c` | Module A: REPL, parser, `fork`/`pipe`/`execvp`/`waitpid` |
| `src/redirection.c`, `jobs.c` | Module B: redirection, job table, mutex/semaphore, monitor thread |
| `src/affinity.c`, `history.c` | Module C: CPU pinning, `cpus` info, bounded history |
| `tests/` | Test plan (`test_plan.md`), unit tests, and `stress_test.sh` |
| `screenshots/` | Verified build, interactive demo, and stress test captures |

## Team

| Member | Module |
|--------|--------|
| Member 1 | A: Processes, Parser, IPC |
| Member 2 | B: Redirection, Threads, Sync |
| Member 3 (`imranbuttcodes`) | C: Affinity, History, Testing |
