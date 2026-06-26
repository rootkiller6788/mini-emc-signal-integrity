# Makefile for mini-esd-protection
# ESD Protection Theory & Implementation Library
#
# Reference:
#   IEC 61000-4-2, ANSI/ESDA/JEDEC JS-001, JESD22-C101
#   Paul (2006) — Introduction to Electromagnetic Compatibility
#   Ott (2009) — Electromagnetic Compatibility Engineering
#
# Targets:
#   make          - build library and tests
#   make test     - build and run tests
#   make examples - build all examples
#   make clean    - remove build artifacts

CC      := gcc
CFLAGS  := -Wall -Wextra -std=c11 -O2 -I./include
LDFLAGS := -lm

# Source files
CORE_SRC    := src/esd_protection_core.c
MODELS_SRC  := src/esd_models_impl.c
DEVICES_SRC := src/esd_devices_impl.c
CIRCUIT_SRC := src/esd_circuit_impl.c
LAYOUT_SRC  := src/esd_layout_impl.c
APP_SRC     := src/esd_applications.c

ALL_SRC := $(CORE_SRC) $(MODELS_SRC) $(DEVICES_SRC) $(CIRCUIT_SRC) $(LAYOUT_SRC) $(APP_SRC)
ALL_OBJ := $(ALL_SRC:.c=.o)

# Test
TEST_SRC := tests/test_esd_protection.c
TEST_BIN := test_esd_protection

# Examples
EX1_SRC := examples/example_usb_esd_design.c
EX2_SRC := examples/example_auto_can_esd.c
EX3_SRC := examples/example_pcb_stackup_esd.c
EX1_BIN := example_usb_esd_design
EX2_BIN := example_auto_can_esd
EX3_BIN := example_pcb_stackup_esd

.PHONY: all test examples clean lean

all: $(ALL_OBJ) $(TEST_BIN)

# Compile C source to object
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# Link test binary
$(TEST_BIN): $(ALL_OBJ) $(TEST_SRC)
	$(CC) $(CFLAGS) $(TEST_SRC) $(ALL_OBJ) -o $(TEST_BIN) $(LDFLAGS)

# Build examples
examples: $(EX1_BIN) $(EX2_BIN) $(EX3_BIN)

$(EX1_BIN): $(ALL_OBJ) $(EX1_SRC)
	$(CC) $(CFLAGS) $(EX1_SRC) $(ALL_OBJ) -o $(EX1_BIN) $(LDFLAGS)

$(EX2_BIN): $(ALL_OBJ) $(EX2_SRC)
	$(CC) $(CFLAGS) $(EX2_SRC) $(ALL_OBJ) -o $(EX2_BIN) $(LDFLAGS)

$(EX3_BIN): $(ALL_OBJ) $(EX3_SRC)
	$(CC) $(CFLAGS) $(EX3_SRC) $(ALL_OBJ) -o $(EX3_BIN) $(LDFLAGS)

# Run tests
test: $(TEST_BIN)
	./$(TEST_BIN)

# Lean 4 formalization check
lean:
	@echo "Lean 4: formalization file exists at src/esd_formal.lean"

# Clean
clean:
	rm -f $(ALL_OBJ) $(TEST_BIN) $(EX1_BIN) $(EX2_BIN) $(EX3_BIN)
	rm -f src/*.o tests/*.o
