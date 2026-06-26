CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2 -g -Iinclude
LDFLAGS = -lm

SRCS = src/emi_suppression_basis.c src/emi_filter_core.c src/emi_component_models.c src/emi_compliance.c src/emi_noise_analysis.c src/emi_suppression_applications.c
OBJS = src/emi_suppression_basis.o src/emi_filter_core.o src/emi_component_models.o src/emi_compliance.o src/emi_noise_analysis.o src/emi_suppression_applications.o

TESTS = tests/test_emi_suppression.c
EXAMPLES = examples/example_smps_emi_filter.c examples/example_usb_ferrite.c examples/example_automotive_emi.c examples/example_medical_emi.c

.PHONY: all clean test examples bench

all: test examples

%.o: %.c include/*.h
	$(CC) $(CFLAGS) -c $< -o $@

tests/%.test: tests/%.c $(OBJS)
	$(CC) $(CFLAGS) $< $(OBJS) -o $@ $(LDFLAGS)

examples/%.exe: examples/%.c $(OBJS)
	$(CC) $(CFLAGS) $< $(OBJS) -o $@ $(LDFLAGS)

test: $(OBJS) $(TESTS:.c=.test)
	@echo "=== Running Tests ==="
	@for t in $(TESTS:.c=.test); do echo "--- $$t ---"; ./$$t || exit 1; done
	@echo "=== All Tests Passed ==="

examples: $(OBJS) $(EXAMPLES:.c=.exe)
	@echo "=== Running Examples ==="
	@for e in $(EXAMPLES:.c=.exe); do echo "--- $$e ---"; ./$$e; done
	@echo "=== All Examples Complete ==="

bench: $(OBJS) benches/emi_bench.c
	$(CC) $(CFLAGS) benches/emi_bench.c $(OBJS) -o benches/emi_bench.bench $(LDFLAGS)
	./benches/emi_bench.bench

clean:
	rm -f src/*.o tests/*.test examples/*.exe benches/*.bench
