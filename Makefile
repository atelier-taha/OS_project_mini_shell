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

clean:
	rm -f bin/*.o $(TARGET)

.PHONY: all run nosync clean
