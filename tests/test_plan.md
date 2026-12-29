# Mini Shell — Test Plan (Module C)

Course: CSCS3551 — Operating Systems (Lab)  
Project: Project 1 — Mini Shell with Pipes, Redirection, and CPU Pinning

## Prerequisites

```bash
make clean && make          # Builds bin/minishell with 0 warnings
make test-parser            # Unit tests for Module A parser (20/20)
gcc -Wall -Wextra -pthread -D_GNU_SOURCE -Isrc tests/test_affinity.c src/affinity.c -o bin/test_affinity && ./bin/test_affinity
```

---

## Test Cases

### Test Case 1: Built-in Commands (`cd`, `history`, `exit`)
- **Purpose:** Verify shell built-ins execute in the parent process and clean up on exit.
- **Steps:**
  ```text
  minishell> cd /tmp
  minishell> pwd
  minishell> history
  minishell> exit
  ```
- **Expected Result:**
  - `pwd` prints `/tmp`.
  - `history` prints numbered entries (`cd /tmp`, `pwd`, `history`).
  - `exit` terminates the shell cleanly with exit code `0` and destroys mutex/semaphore resources.

---

### Test Case 2: Multi-Stage Pipeline (3+ Commands) with Redirection (`<`, `>`, `>>`)
- **Purpose:** Verify `pipe()`, `dup2()`, `fork()`, `execvp()`, and file redirection working together.
- **Steps:**
  ```text
  minishell> printf "alpha\nerror one\nbeta\nerror two\n" > /tmp/ms_in.txt
  minishell> cat < /tmp/ms_in.txt | grep error | sort > /tmp/ms_out.txt
  minishell> echo "done" >> /tmp/ms_out.txt
  minishell> cat /tmp/ms_out.txt
  ```
- **Expected Result:**
  - `/tmp/ms_out.txt` contains:
    ```text
    error one
    error two
    done
    ```
  - No leftover open file descriptors or zombie processes.

---

### Test Case 3: CPU Affinity (`cpu N`, `cpu N <cmd>`, `cpus`)
- **Purpose:** Verify `sched_setaffinity()`, `sched_getcpu()`, and `get_nprocs()` dynamic validation.
- **Steps:**
  ```text
  minishell> cpus
  minishell> cpu 0
  minishell> cpus
  minishell> cpu 1 echo pinned_once
  minishell> cpu 999 echo bad_cpu
  minishell> cpu -1
  ```
- **Expected Result:**
  - `cpus` prints total CPUs (`get_nprocs()`), current CPU, shell active CPU, and affinity mask.
  - `cpu 0` pins the shell to CPU 0 and prints the PID and CPU number.
  - `cpu 1 echo pinned_once` runs `echo` on CPU 1 without changing the shell's active CPU (`0`).
  - `cpu 999 ...` and `cpu -1` are rejected with a clear range error (`0 to N-1`).

---

### Test Case 4: Background Jobs (`&`) and Monitor Thread Synchronization
- **Purpose:** Verify background execution, mutex-protected job table, semaphore signaling, and zombie reaping.
- **Steps:**
  ```text
  minishell> sleep 1 &
  minishell> sleep 2 &
  minishell> echo foreground_ok
  ```
  Wait 3 seconds, then check `ps -eo pid,ppid,stat,comm | grep Z` from another terminal or after `exit`.
- **Expected Result:**
  - Shell prints `[background] pid <PID> started` immediately and returns the prompt without blocking.
  - When each background job finishes, the monitor thread wakes via `sem_wait()` (no busy waiting), reaps the child with `waitpid(..., WNOHANG)`, and prints Job ID, PID, monitor thread ID, CPU number, and exit status.
  - Zero zombie (`Z`) processes remain.

---

### Test Case 5: Input Validation & Error Handling
- **Purpose:** Verify syntax errors, unknown commands, and missing files are handled gracefully without crashing.
- **Steps:**
  ```text
  minishell> ls |
  minishell> | wc
  minishell> cat < /nonexistent_file_xyz
  minishell> nonexistent_cmd_123
  ```
- **Expected Result:**
  - `ls |` and `| wc` print clear syntax error messages.
  - `cat < /nonexistent_file_xyz` prints a `perror` file-open error in the child without crashing the shell.
  - `nonexistent_cmd_123` prints `minishell: nonexistent_cmd_123: command not found`.

---

### Test Case 6: Stress Test (Heavy Pipelines + Background Jobs)
- **Purpose:** Verify stability, memory/descriptor cleanup, and zero zombie processes under heavy load.
- **Command:**
  ```bash
  ./tests/stress_test.sh
  ```
- **Expected Result:**
  - Executes 25 three-stage pipelines with redirection, 15 CPU-pinned commands, and 15 background jobs.
  - Final output matches expected counts and `ps` confirms `0` zombie processes.

---

### Test Case 7: No-Synchronization Race Condition Demo (`make nosync`)
- **Purpose:** Demonstrate why mutex and semaphore synchronization are required in Module B (`jobs.c`).
- **Command:**
  ```bash
  make nosync
  ./bin/minishell
  ```
  Submit multiple rapid background jobs (e.g., `sleep 0.1 &` repeated 20+ times in one script).
- **Expected Result:**
  - With `-DNO_SYNC` (mutex and semaphore disabled), concurrent updates to the shared `jobs[]` table between the main thread (`jobs_add`) and the monitor thread cause race conditions (lost job entries, corrupted/duplicate slots, or missed reaping notifications), whereas the default synchronized build handles all jobs cleanly.
