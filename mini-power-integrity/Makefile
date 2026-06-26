# Power Integrity Module ¡ª Makefile
# Type "make test" to build and run all tests

CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2 -g
LDFLAGS = -lm

SRC_DIR = src
INC_DIR = include
TST_DIR = tests
EXM_DIR = examples
DEM_DIR = demos
BEN_DIR = benches

# Source files
SRCS = $(SRC_DIR)/pi_pdn.c $(SRC_DIR)/pi_decoupling.c        $(SRC_DIR)/pi_simulation.c $(SRC_DIR)/pi_analysis.c        $(SRC_DIR)/pi_optimization.c

# Test targets
TESTS = $(TST_DIR)/test_pdn $(TST_DIR)/test_decoupling         $(TST_DIR)/test_simulation $(TST_DIR)/test_analysis

# Example targets
EXAMPLES = $(EXM_DIR)/example_fpga_pdn $(EXM_DIR)/example_ddr_pdn            $(EXM_DIR)/example_decoupling_opt

# Demo target
DEMO = $(DEM_DIR)/pdn_profile_demo

# Bench target
BENCH = $(BEN_DIR)/bench_pdn

.PHONY: all test examples demo bench clean

all: test examples demo

test: $(TESTS)
	@echo
	@echo === Running Tests ===
	@for t in $(TESTS); do echo; ./$$t; done

examples: $(EXAMPLES)
	@echo
	@echo === Running Examples ===
	@for e in $(EXAMPLES); do echo; ./$$e; done

demo: $(DEMO)
	@echo === Running Demo ===
	./$(DEMO)

bench: $(BENCH)
	@echo === Running Benchmark ===
	./$(BENCH)

# Build rules for tests
$(TST_DIR)/test_pdn: $(TST_DIR)/test_pdn.c $(SRCS)
	$(CC) $(CFLAGS) -I$(INC_DIR) $< $(SRCS) -o $@ $(LDFLAGS)

$(TST_DIR)/test_decoupling: $(TST_DIR)/test_decoupling.c $(SRCS)
	$(CC) $(CFLAGS) -I$(INC_DIR) $< $(SRCS) -o $@ $(LDFLAGS)

$(TST_DIR)/test_simulation: $(TST_DIR)/test_simulation.c $(SRCS)
	$(CC) $(CFLAGS) -I$(INC_DIR) $< $(SRCS) -o $@ $(LDFLAGS)

$(TST_DIR)/test_analysis: $(TST_DIR)/test_analysis.c $(SRCS)
	$(CC) $(CFLAGS) -I$(INC_DIR) $< $(SRCS) -o $@ $(LDFLAGS)

# Build rules for examples
$(EXM_DIR)/example_fpga_pdn: $(EXM_DIR)/example_fpga_pdn.c $(SRCS)
	$(CC) $(CFLAGS) -I$(INC_DIR) $< $(SRCS) -o $@ $(LDFLAGS)

$(EXM_DIR)/example_ddr_pdn: $(EXM_DIR)/example_ddr_pdn.c $(SRCS)
	$(CC) $(CFLAGS) -I$(INC_DIR) $< $(SRCS) -o $@ $(LDFLAGS)

$(EXM_DIR)/example_decoupling_opt: $(EXM_DIR)/example_decoupling_opt.c $(SRCS)
	$(CC) $(CFLAGS) -I$(INC_DIR) $< $(SRCS) -o $@ $(LDFLAGS)

# Build rules for demo
$(DEM_DIR)/pdn_profile_demo: $(DEM_DIR)/pdn_profile_demo.c $(SRCS)
	$(CC) $(CFLAGS) -I$(INC_DIR) $< $(SRCS) -o $@ $(LDFLAGS)

# Build rules for bench
$(BEN_DIR)/bench_pdn: $(BEN_DIR)/bench_pdn.c $(SRCS)
	$(CC) $(CFLAGS) -I$(INC_DIR) $< $(SRCS) -o $@ $(LDFLAGS)

clean:
	rm -f $(TST_DIR)/test_pdn $(TST_DIR)/test_decoupling 	      $(TST_DIR)/test_simulation $(TST_DIR)/test_analysis 	      $(EXM_DIR)/example_fpga_pdn $(EXM_DIR)/example_ddr_pdn 	      $(EXM_DIR)/example_decoupling_opt 	      $(DEM_DIR)/pdn_profile_demo $(BEN_DIR)/bench_pdn 	      *.o $(SRC_DIR)/*.o $(TST_DIR)/*.o
