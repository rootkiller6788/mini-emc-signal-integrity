# Makefile — mini-grounding-shielding
CC       = gcc
CFLAGS   = -std=c11 -Wall -Wextra -O2 -g -Iinclude -D_USE_MATH_DEFINES
LDFLAGS  = -lm

LIB_SRCS = src/grounding_core.c \
           src/shielding_core.c \
           src/grounding_methods.c \
           src/shielding_methods.c \
           src/emc_applications.c

LIB_OBJS = $(LIB_SRCS:.c=.o)

TEST_SRC  = tests/test_ground_shield.c
TEST_BIN  = tests/test_ground_shield

EX_SRC1 = examples/example_faraday_cage.c
EX_SRC2 = examples/example_pcb_grounding.c
EX_SRC3 = examples/example_cable_shielding.c
EX_BIN1 = examples/example_faraday_cage
EX_BIN2 = examples/example_pcb_grounding
EX_BIN3 = examples/example_cable_shielding

.PHONY: all clean test examples run-ex1 run-ex2 run-ex3

all: test examples

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

$(TEST_BIN): $(TEST_SRC) $(LIB_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

test: $(TEST_BIN)
	./$(TEST_BIN)

$(EX_BIN1): $(EX_SRC1) $(LIB_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(EX_BIN2): $(EX_SRC2) $(LIB_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(EX_BIN3): $(EX_SRC3) $(LIB_OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

examples: $(EX_BIN1) $(EX_BIN2) $(EX_BIN3)

run-ex1: $(EX_BIN1)
	./$(EX_BIN1)

run-ex2: $(EX_BIN2)
	./$(EX_BIN2)

run-ex3: $(EX_BIN3)
	./$(EX_BIN3)

clean:
	rm -f src/*.o
	rm -f $(TEST_BIN)
	rm -f $(EX_BIN1) $(EX_BIN2) $(EX_BIN3)
