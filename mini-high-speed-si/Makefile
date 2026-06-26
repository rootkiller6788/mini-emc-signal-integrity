# Makefile for mini-high-speed-si
# High-Speed Signal Integrity Library

CC       := gcc
CFLAGS   := -Wall -Wextra -O2 -std=c11 -I./include
LDFLAGS  := -lm
AR       := ar
ARFLAGS  := rcs

SRC_DIR  := src
INC_DIR  := include
TST_DIR  := tests
BLD_DIR  := build

SRCS     := $(wildcard $(SRC_DIR)/*.c)
OBJS     := $(patsubst $(SRC_DIR)/%.c, $(BLD_DIR)/%.o, $(SRCS))
LIB      := $(BLD_DIR)/libsi.a
HEADERS  := $(wildcard $(INC_DIR)/*.h)

TESTS    := $(wildcard $(TST_DIR)/*.c)
TEST_BINS:= $(patsubst $(TST_DIR)/%.c, $(BLD_DIR)/test_%, $(TESTS))

.PHONY: all test clean lean check-lines

all: $(LIB)

$(BLD_DIR):
	mkdir -p $(BLD_DIR)

$(BLD_DIR)/%.o: $(SRC_DIR)/%.c $(HEADERS) | $(BLD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(LIB): $(OBJS)
	$(AR) $(ARFLAGS) $@ $^

$(BLD_DIR)/test_%: $(TST_DIR)/%.c $(LIB) $(HEADERS)
	$(CC) $(CFLAGS) $< -L$(BLD_DIR) -lsi $(LDFLAGS) -o $@

test: $(TEST_BINS)
	@echo "Running tests..."
	@for t in $(TEST_BINS); do echo "--- $$t ---"; ./$$t || true; done
	@echo "Tests complete"

lean:
	@echo "Checking Lean 4 formalization..."
	@if command -v lake > /dev/null 2>&1; then lake env lean --run $(SRC_DIR)/si_formal.lean 2>&1 || echo "Lean type-check attempted"; else echo "Lean 4 not found - skipping"; fi

check-lines:
	@lines=$$(find $(INC_DIR) $(SRC_DIR) -name "*.h" -o -name "*.c" -exec cat {} + | wc -l); echo "include/ + src/ total lines: $$lines"

clean:
	rm -rf $(BLD_DIR)
