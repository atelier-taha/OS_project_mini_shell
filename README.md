<div align="center">

# Mini Shell (`minishell`)

**A Multi-Process, Multi-Threaded Linux Command-Line Shell with Pipelines, I/O Redirection, Background Job Monitoring, and CPU Affinity Pinning**

![Language](https://img.shields.io/badge/C-POSIX-00599C?style=for-the-badge&logo=c&logoColor=white)
![Platform](https://img.shields.io/badge/Linux-Ubuntu%20%2F%20WSL-FCC624?style=for-the-badge&logo=linux&logoColor=black)
![Build](https://img.shields.io/badge/GCC-0%20Warnings-2EA44F?style=for-the-badge&logo=gnu&logoColor=white)
![Concurrency](https://img.shields.io/badge/Concurrency-Pthreads%20%26%20Semaphores-6f42c1?style=for-the-badge)
![Tests](https://img.shields.io/badge/Tests-50%2F50%20Passing-brightgreen?style=for-the-badge)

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

```mermaid
flowchart TD
    REPL["REPL + CWD Prompt (main.c)"] --> Parser["Module A: Parser (parser.c)"]
    Parser -->|Built-in| Builtins["Built-ins: cd, exit, history, cpu, cpus"]
    Parser -->|External / Pipeline| Exec["Module A: Executor (executor.c)"]

    Exec -->|"fork() + pipe() + dup2()"| Child1["Child Process 1"]
    Child1 -->|"pipe stdout -> stdin"| Child2["Child Process N"]
    Child1 --> Pin1["Module C: pin_process_to_cpu()"]
    Child1 --> Redir1["Module B: apply_redirection()"]
    Pin1 --> Execvp1["execvp()"]
    Redir1 --> Execvp1

    Exec -->|"Background '&'"| JobTable["Module B: Job Table (pthread_mutex_t)"]
    JobTable -->|"sem_post() / SIGCHLD"| Monitor["Module B: Monitor Thread (pthread)"]
    Monitor -->|"sem_wait() + waitpid(WNOHANG)"| Reap["Reap Child & Print PID, TID, CPU#"]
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

## Setup & Usage Guide

### 1. Prerequisites
- **OS:** Ubuntu / Linux (or WSL on Windows)
- **Tools:** `gcc` and `make` (`sudo apt update && sudo apt install build-essential`)

### 2. Clone & Build
```bash
git clone https://github.com/atelier-taha/OS_project_mini_shell.git
cd OS_project_mini_shell
make clean && make
```

### 3. Run the Shell
```bash
make run          # Or run ./bin/minishell directly
make nosync       # Optional: build with -DNO_SYNC to demonstrate race conditions
```

### 4. Command Reference

| Command / Syntax | Description | Example |
|---|---|---|
| `cd <dir>` | Change the shell's working directory | `cd /tmp` |
| `history` | Show numbered list of previous commands | `history` |
| `cpu <N>` | Pin the shell (and future commands) to CPU core `N` | `cpu 0` |
| `cpu <N> <cmd>` | Run a single command pinned to CPU core `N` | `cpu 1 echo hello` |
| `cpus [pid]` | Show total CPUs, current CPU, and affinity mask | `cpus` or `cpus 1234` |
| `cmd1 \| cmd2 \| cmd3` | Chain commands with pipes | `cat in.txt \| grep err \| sort` |
| `<`, `>`, `>>` | Redirect stdin, stdout (overwrite), stdout (append) | `sort < in.txt >> out.txt` |
| `<cmd> &` | Run a command in the background (reaped by monitor thread) | `sleep 2 &` |
| `exit` | Cleanly reap background jobs, free resources, and exit | `exit` |

### 5. Example Session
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

| Member | GitHub | Module | Responsibilities |
|---|---|---|---|
| **Taha Saqib** | [@atelier-taha](https://github.com/atelier-taha) | **Module A** — Processes, Parser & IPC | `main.c`, `parser.c`, `executor.c`, `test_parser.c` |
| **Salman** | [@salmanscodes](https://github.com/salmanscodes) | **Module B** — Redirection, Threads & Sync | `redirection.c`, `jobs.c`, `test_redirection.c`, `test_jobs.c` |
| **Imran** | [@imranbuttcodes](https://github.com/imranbuttcodes) | **Module C** — Affinity, History & Testing | `affinity.c`, `history.c`, `test_affinity.c`, `test_plan.md`, `stress_test.sh` |
