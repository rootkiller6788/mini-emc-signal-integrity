CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2 -g -Iinclude
LDFLAGS = -lm

# All source files
SRCS = src/emc_basics.c src/emc_coupling.c src/emc_shielding.c src/emc_filtering.c src/emc_transmission_line.c src/emc_measurement.c
OBJS = $(SRCS:.c=.o)

# Test files
TESTS = tests/test_emc_basics.c tests/test_emc_coupling.c tests/test_emc_shielding.c tests/test_emc_filtering.c tests/test_emc_tl.c
# Example files
EXAMPLES = examples/example_emc_signal_spectrum.c examples/example_shielding_design.c examples/example_conducted_emission.c examples/example_crosstalk.c

.PHONY: all clean test examples bench

all: test examples

%.o: %.c include/*.h
	$(CC) $(CFLAGS) -c $< -o $@

tests/%.test: tests/%.c $(OBJS)
	$(CC) $(CFLAGS) $< $(OBJS) -o $@ $(LDFLAGS)

examples/%.exe: examples/%.c $(OBJS)
	$(CC) $(CFLAGS) $< $(OBJS) -o $@ $(LDFLAGS)

test: $(OBJS) $(TESTS:.c=.test)
	@echo "=== Running EMC Tests ==="
	@for t in $(TESTS:.c=.test); do echo "--- $$t ---"; ./$$t || exit 1; done
	@echo "=== All EMC Tests Passed ==="

examples: $(OBJS) $(EXAMPLES:.c=.exe)
	@echo "=== Running EMC Examples ==="
	@for e in $(EXAMPLES:.c=.exe); do echo "--- $$e ---"; ./$$e; done
	@echo "=== All EMC Examples Complete ==="

bench: $(OBJS) benches/emc_bench.c
	$(CC) $(CFLAGS) benches/emc_bench.c $(OBJS) -o benches/emc_bench.bench $(LDFLAGS)
	./benches/emc_bench.bench

clean:
	rm -f src/*.o tests/*.test examples/*.exe benches/*.bench