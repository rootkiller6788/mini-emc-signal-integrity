# Makefile for mini-pcb-layout
# Part of mini-electronic-info / mini-emc-signal-integrity

CC       = gcc
CFLAGS   = -std=gnu11 -Wall -Wextra -O2
LDFLAGS  = -lm
INCDIR   = include
SRCDIR   = src
TSTDIR   = tests
EXAMDIR  = examples
BUILDDIR = build

SRCS = $(SRCDIR)/emc_layout_partition.c \
       $(SRCDIR)/emc_layout_ground.c \
       $(SRCDIR)/emc_layout_routing.c \
       $(SRCDIR)/emc_layout_placement.c \
       $(SRCDIR)/emc_layout_shielding.c \
       $(SRCDIR)/emc_layout_iofilter.c

OBJS = $(SRCS:$(SRCDIR)/%.c=$(BUILDDIR)/%.o)

TEST_SRC = $(TSTDIR)/test_main.c
TEST_BIN = $(BUILDDIR)/test_runner

HEADERS = $(INCDIR)/emc_layout_partition.h \
          $(INCDIR)/emc_layout_ground.h \
          $(INCDIR)/emc_layout_routing.h \
          $(INCDIR)/emc_layout_placement.h \
          $(INCDIR)/emc_layout_shielding.h \
          $(INCDIR)/emc_layout_iofilter.h

.PHONY: all clean test examples

all: $(BUILDDIR) $(OBJS) test examples
	@echo "=== Build complete ==="

$(BUILDDIR):
	mkdir -p $(BUILDDIR)

$(BUILDDIR)/%.o: $(SRCDIR)/%.c $(HEADERS) | $(BUILDDIR)
	$(CC) $(CFLAGS) -I$(INCDIR) -c $< -o $@

$(TEST_BIN): $(OBJS) $(TEST_SRC) | $(BUILDDIR)
	$(CC) $(CFLAGS) -I$(INCDIR) -o $@ $(TEST_SRC) $(OBJS) $(LDFLAGS)

test: $(TEST_BIN)
	@echo "=== Running tests ==="
	$(TEST_BIN)

examples: $(HEADERS) $(SRCS)
	@for f in $(EXAMDIR)/*.c; do \
		name=$$(basename $$f .c); \
		echo "Building $$name..."; \
		$(CC) $(CFLAGS) -I$(INCDIR) -o $(BUILDDIR)/$$name $$f $(SRCS) $(LDFLAGS); \
	done

clean:
	rm -rf $(BUILDDIR)

help:
	@echo "Targets: all test examples clean"
