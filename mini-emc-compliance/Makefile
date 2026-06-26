# Makefile for mini-emc-compliance
CC      := gcc
CFLAGS  := -std=c11 -Wall -Wextra -O2 -I./include
LDFLAGS := -lm

SRC_DIR   := src
INC_DIR   := include
TEST_DIR  := tests
EX_DIR    := examples
BUILD_DIR := build

SOURCES := $(SRC_DIR)/emc_compliance.c \
           $(SRC_DIR)/emc_emission.c \
           $(SRC_DIR)/emc_immunity.c \
           $(SRC_DIR)/emc_coupling.c \
           $(SRC_DIR)/emc_filter.c \
           $(SRC_DIR)/emc_pcb.c \
           $(SRC_DIR)/emc_grounding.c \
           $(SRC_DIR)/emc_automotive.c \
           $(SRC_DIR)/emc_medical.c

OBJECTS := $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.o,$(SOURCES))

EXAMPLES := $(BUILD_DIR)/example_emission_scan \
            $(BUILD_DIR)/example_shielding_design \
            $(BUILD_DIR)/example_automotive_emc

.PHONY: all test clean examples

all: examples

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

# Example: emission scan
$(BUILD_DIR)/example_emission_scan: $(OBJECTS) $(EX_DIR)/example_emission_scan.c
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -o $@ $(EX_DIR)/example_emission_scan.c $(SOURCES) $(LDFLAGS)

# Example: shielding design
$(BUILD_DIR)/example_shielding_design: $(OBJECTS) $(EX_DIR)/example_shielding_design.c
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -o $@ $(EX_DIR)/example_shielding_design.c $(SOURCES) $(LDFLAGS)

# Example: automotive EMC
$(BUILD_DIR)/example_automotive_emc: $(OBJECTS) $(EX_DIR)/example_automotive_emc.c
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -o $@ $(EX_DIR)/example_automotive_emc.c $(SOURCES) $(LDFLAGS)

examples: $(EXAMPLES)

# Test
$(BUILD_DIR)/test_emc: $(OBJECTS) $(TEST_DIR)/test_emc.c
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -o $@ $(TEST_DIR)/test_emc.c $(SOURCES) $(LDFLAGS)

test: $(BUILD_DIR)/test_emc
	$(BUILD_DIR)/test_emc

clean:
	rm -rf $(BUILD_DIR)

help:
	@echo "Targets: all examples test clean help"
	@find . \( -path "./include/*.h" -o -path "./src/*.c" -o -path "./src/*.lean" \) -exec cat {} + 2>/dev/null | wc -l | xargs echo "Total lines (include/ + src/):"
