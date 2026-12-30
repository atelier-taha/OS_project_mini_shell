#!/usr/bin/env bash
# stress_test.sh - Module C automated stress test for Mini Shell
# Usage: ./tests/stress_test.sh [path-to-shell-binary]

set -u

SHELL_BIN="${1:-./bin/minishell}"
TMP_DIR="$(mktemp -d /tmp/minishell_stress.XXXXXX)"
PASS=0
FAIL=0

cleanup() {
    rm -rf "$TMP_DIR"
}
trap cleanup EXIT

if [ ! -x "$SHELL_BIN" ]; then
    echo "Error: '$SHELL_BIN' not found or not executable. Run 'make' first."
    exit 1
fi

echo "=== Mini Shell Stress Test ==="
echo "Binary : $SHELL_BIN"
echo "Workdir: $TMP_DIR"

# Generate test input file (1000 lines)
seq 1 1000 | awk '{ if ($1 % 5 == 0) print "error line " $1; else print "info line " $1 }' > "$TMP_DIR/data.txt"

# Build batch script for the shell:
# - 25 three-stage pipelines with redirection
# - 15 CPU-pinned commands across available CPUs
# - 15 background jobs
# - history & cpus built-ins
NPROCS="$(nproc)"
SCRIPT="$TMP_DIR/commands.txt"
: > "$SCRIPT"

for i in $(seq 1 25); do
    echo "cat < $TMP_DIR/data.txt | grep error | wc -l > $TMP_DIR/pipe_$i.out" >> "$SCRIPT"
done

for i in $(seq 1 15); do
    CPU=$(( (i - 1) % NPROCS ))
    echo "cpu $CPU echo pinned_$i >> $TMP_DIR/pinned.out" >> "$SCRIPT"
done

for i in $(seq 1 15); do
    echo "sleep 0.1 &" >> "$SCRIPT"
done

echo "cpus" >> "$SCRIPT"
echo "history" >> "$SCRIPT"
echo "exit" >> "$SCRIPT"

# Run the shell with the stress script
"$SHELL_BIN" < "$SCRIPT" > "$TMP_DIR/shell_stdout.log" 2> "$TMP_DIR/shell_stderr.log"
RC=$?

if [ "$RC" -eq 0 ]; then
    echo "[OK] Shell exited cleanly (rc=0)"
    PASS=$((PASS + 1))
else
    echo "[FAIL] Shell exited with rc=$RC"
    FAIL=$((FAIL + 1))
fi

# Verify all 25 pipeline outputs equal 200 (1000 / 5 = 200 error lines)
PIPE_OK=1
for i in $(seq 1 25); do
    VAL="$(tr -d '[:space:]' < "$TMP_DIR/pipe_$i.out" 2>/dev/null || echo "")"
    if [ "$VAL" != "200" ]; then
        echo "[FAIL] Pipeline $i output was '$VAL' (expected 200)"
        PIPE_OK=0
        break
    fi
done

if [ "$PIPE_OK" -eq 1 ]; then
    echo "[OK] All 25 three-stage pipelines produced exact output (200)"
    PASS=$((PASS + 1))
else
    FAIL=$((FAIL + 1))
fi

# Verify all 15 CPU-pinned commands ran
PIN_LINES="$(wc -l < "$TMP_DIR/pinned.out" 2>/dev/null || echo 0)"
if [ "$PIN_LINES" -eq 15 ]; then
    echo "[OK] All 15 CPU-pinned commands completed"
    PASS=$((PASS + 1))
else
    echo "[FAIL] Expected 15 pinned outputs, got $PIN_LINES"
    FAIL=$((FAIL + 1))
fi

# Check for any zombie processes in user session
ZOMBIES="$(ps -u "$USER" -o stat= | grep -c '^Z' || true)"
if [ "$ZOMBIES" -eq 0 ]; then
    echo "[OK] Zero zombie processes found"
    PASS=$((PASS + 1))
else
    echo "[WARN] Found $ZOMBIES zombie process(es) in user session"
fi

echo "=== Summary: $PASS passed, $FAIL failed ==="
[ "$FAIL" -eq 0 ]
