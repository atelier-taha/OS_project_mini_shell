# Mini Shell - build with:  make        (output: bin/minishell)
# Run with:                 make run
# Race-condition demo:      make nosync (builds with -DNO_SYNC)
# Clean up:                 make clean

CC     = gcc
# -Wall -Wextra   : turn on warnings (project rule: zero warnings)
# -pthread        : needed for threads, mutex and semaphores
# -D_GNU_SOURCE   : exposes Linux-only calls like sched_setaffinity
CFLAGS = -Wall -Wextra -pthread -D_GNU_SOURCE

SRC    = $(wildcard src/*.c)
OBJ    = $(patsubst src/%.c,bin/%.o,$(SRC))
TARGET = bin/minishell

all: $(TARGET)

# link all object files into the final program
$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ)

# compile each src/x.c into bin/x.o (rebuild if shell.h changes too)
bin/%.o: src/%.c src/shell.h
	@mkdir -p bin
	$(CC) $(CFLAGS) -c $< -o $@

run: all
	./$(TARGET)

# same program, but mutex/semaphore disabled to show race conditions
nosync: clean
	$(MAKE) CFLAGS="$(CFLAGS) -DNO_SYNC" all

# Module A unit test: parser only (no other module needed)
test-parser: tests/test_parser.c src/parser.c src/shell.h
	@mkdir -p bin
	$(CC) $(CFLAGS) -Isrc -o bin/test_parser tests/test_parser.c src/parser.c
	./bin/test_parser

# Module A alone: real main/parser/executor + test stand-ins for B and C
shell-stub: src/main.c src/parser.c src/executor.c tests/stubs.c src/shell.h
	@mkdir -p bin
	$(CC) $(CFLAGS) -Isrc -o bin/minishell_stub src/main.c src/parser.c src/executor.c tests/stubs.c

clean:
	rm -f bin/*.o $(TARGET) bin/test_parser bin/minishell_stub

.PHONY: all run nosync test-parser shell-stub clean
