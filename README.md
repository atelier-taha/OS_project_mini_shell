<div align="center">

# Mini Shell (`minishell`)

**A Multi-Process, Multi-Threaded Linux Command-Line Shell with Pipelines, I/O Redirection, Background Job Monitoring, and CPU Affinity Pinning**

![Language](https://img.shields.io/badge/Language-C%20(POSIX)-blue?style=flat-square)
![Platform](https://img.shields.io/badge/Platform-Ubuntu%20%2F%20Linux-orange?style=flat-square)
![Compiler](https://img.shields.io/badge/Build-gcc%20-Wall%20-Wextra%20(0%20warnings)-brightgreen?style=flat-square)
![Course](https://img.shields.io/badge/Course-CSCS3551%20OS%20Lab-purple?style=flat-square)

*University of Central Punjab (FOIT) — Operating Systems (Lab) Semester Project*

</div>

---

## Overview

`minishell` is a custom Unix/Linux shell written in C that brings core Operating Systems concepts together into a single modular program:

- **Process Creation & IPC:** `fork()`, `execvp()`, `waitpid()`, and multi-stage `pipe()` + `dup2()` pipelines
- **File Redirection:** Input (`<`), output overwrite (`>`), and output append (`>>`)
- **Multithreading & Synchronization:** Dedicated job-monitor `pthread` with a `pthread_mutex_t`-protected job table, POSIX `sem_t` + `SIGCHLD` wakeup (zero busy waiting), and `-DNO_SYNC` race-condition demo
- **CPU Affinity & Scheduling Control:** Dynamic core detection (`get_nprocs()`), process pinning (`sched_setaffinity()`), and live CPU reporting (`sched_getcpu()`, `sched_getaffinity()`)

---

## Architecture

```text
+-------------------------------------------------------------------------+
|                       Mini Shell Process (main.c)                       |
|                                                                         |
|   [REPL + CWD Prompt] ---> [Module A: Parser] ---> [Built-in Dispatch]  |
|                                   |                 (cd, exit, history, |
|                                   v                  cpu, cpus)         |
|                         [Module A: Executor]                            |
|                           /       |        \                            |
|                    (pipe 0)    (pipe 1)   (if '&' background)           |
|                       v           v              v                      |
|                   [Child 1] -> [Child 2]   [Module B: Job Table]        |
|                   - Module C:  pin_cpu     (protected by mutex)         |
|                   - Module B:  redirect      ^               |          |
|                   - execvp()                 |         sem_post()       |
|                                              |               v          |
|                                    [Module B: Monitor Thread (pthread)] |
|                                    (sem_wait -> waitpid WNOHANG ->      |
|                                     prints Job ID, PID, TID, CPU#, exit)|
+-------------------------------------------------------------------------+
```

---

## Key Features

| Category | Capabilities |
|---|---|
| **Built-in Commands** | `cd <dir>`, `exit`, `history`, `cpu <N>`, `cpu <N> <cmd> [args...]`, `cpus [pid]` |
| **Dynamic Prompt** | Displays current working directory (`minishell:/path> `) via `getcwd()` |
| **Pipelines** | Supports 3+ chained commands (`cmd1 \| cmd2 \| cmd3`) with clean pipe FD closing |
| **Redirection** | `<` (stdin), `>` (stdout overwrite), `>>` (stdout append) |
| **Background Jobs (`&`)** | Non-blocking execution; reaped asynchronously by monitor thread (**0 zombies**) |
| **CPU Affinity** | Pin shell or single commands to specific cores; rejects invalid cores (`< 0` or `>= get_nprocs()`) |
| **Race Demo (`nosync`)** | `make nosync` compiles with `-DNO_SYNC` to demonstrate unsynchronized job-table races |

---

## Quick Start

### Build & Run
```bash
make          # Compile bin/minishell with gcc -Wall -Wextra -pthread -D_GNU_SOURCE
make run      # Build and launch ./bin/minishell
make nosync   # Build with -DNO_SYNC to demonstrate race conditions
make clean    # Remove object files and binaries
```

### Example Session
```text
minishell:/home/user/OS_project_mini_shell> cd /tmp
minishell:/tmp> cpus
Total CPUs available : 8 (0 to 7)
Currently running on : CPU 0
Shell active CPU     : none (OS scheduler default)
Affinity mask (pid 20154): [0, 1, 2, 3, 4, 5, 6, 7]

minishell:/tmp> cpu 0
shell (pid 20154) is now pinned to CPU 0 (running on CPU 0)

minishell:/tmp> cpu 1 echo pinned_once
pinned_once

minishell:/tmp> cat < input.txt | grep error | sort > out.txt
minishell:/tmp> sleep 1 &
[background] pid 20164 started
[job 1] pid 20164 done (exit=0, tid=131135799555776, cpu=1): sleep 1 &
```

---

## Verification & Test Suite

| Test | Command | Result |
|---|---|---|
| **Parser Unit Tests (Module A)** | `make test-parser` | **20 / 20 passed** |
| **Redirection Unit Tests (Module B)** | `gcc -Wall -Wextra -pthread -D_GNU_SOURCE -Isrc tests/test_redirection.c src/redirection.c -o bin/test_redirection && ./bin/test_redirection` | **4 / 4 passed** |
| **Job Monitor Unit Tests (Module B)** | `gcc -Wall -Wextra -pthread -D_GNU_SOURCE -Isrc tests/test_jobs.c src/jobs.c -o bin/test_jobs && ./bin/test_jobs` | **2 / 2 passed** |
| **CPU Affinity Unit Tests (Module C)** | `gcc -Wall -Wextra -pthread -D_GNU_SOURCE -Isrc tests/test_affinity.c src/affinity.c -o bin/test_affinity && ./bin/test_affinity` | **20 / 20 passed** |
| **Automated Stress Test** | `./tests/stress_test.sh ./bin/minishell` | **4 / 4 passed (0 zombies)** |

---

## Screenshots

### 1. Clean Build & Unit Tests (`0` Warnings)
![Build and Unit Tests](screenshots/01_build_and_unit_tests.png)

### 2. Interactive Shell Demo (`cd`, `cpus`, `cpu`, Pipelines, Redirection, `&`, `history`)
![Interactive Shell Demo](screenshots/02_interactive_shell_demo.png)

### 3. Automated Stress Test & `-DNO_SYNC` Build
![Stress Test and No-Sync Build](screenshots/03_stress_and_nosync.png)

---

## Repository Structure

```text
OS_project_mini_shell/
├── Makefile                  # Build targets: all, run, nosync, test-parser, shell-stub, clean
├── README.md                 # Project documentation & verified screenshots
├── screenshots/              # Terminal captures of build, interactive demo, and stress test
├── src/
│   ├── shell.h               # Shared structs and module interface contract
│   ├── main.c                # Module A: REPL loop, dynamic cwd prompt, built-in dispatch
│   ├── parser.c              # Module A: Tokenizer and pipeline/redirection parser
│   ├── executor.c            # Module A: fork(), pipe(), dup2(), execvp(), waitpid()
│   ├── redirection.c         # Module B: <, >, >> file descriptor redirection
│   ├── jobs.c                # Module B: Job table, mutex, semaphore, SIGCHLD & monitor thread
│   ├── affinity.c            # Module C: cpu/cpus helpers, sched_setaffinity(), sched_getcpu()
│   └── history.c             # Module C: Bounded circular command history buffer
└── tests/
    ├── test_plan.md          # 7 documented test cases & expected outputs
    ├── test_parser.c         # Module A parser unit tests
    ├── test_redirection.c    # Module B redirection unit tests
    ├── test_jobs.c           # Module B job-monitor & cleanup tests
    ├── test_affinity.c       # Module C CPU affinity & validation tests
    ├── stress_test.sh        # Automated stress test (25 pipelines, 15 pinned cmds, 15 bg jobs)
    └── stubs.c               # Standalone stubs for Module A testing
```

---

## Team & Module Ownership

| Member | Module | Responsibilities |
|---|---|---|
| **Member 1** | **Module A** — Processes, Parser & IPC | `main.c`, `parser.c`, `executor.c`, `test_parser.c` |
| **Member 2** | **Module B** — Redirection, Threads & Sync | `redirection.c`, `jobs.c`, `test_redirection.c`, `test_jobs.c` |
| **Member 3 (`imranbuttcodes`)** | **Module C** — Affinity, History & Testing | `affinity.c`, `history.c`, `test_affinity.c`, `test_plan.md`, `stress_test.sh` |
