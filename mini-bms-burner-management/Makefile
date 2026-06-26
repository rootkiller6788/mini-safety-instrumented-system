# Makefile — mini-bms-burner-management
# Burner Management System with IEC 61508/61511 SIL Verification
#
# Targets:
#   make          — build all (library + tests + examples + bench + demo)
#   make test     — build and run all tests
#   make examples — build example programs
#   make bench    — build and run benchmarks
#   make demo     — build and run demo
#   make clean    — remove build artifacts

CC       := gcc
CFLAGS   := -std=c11 -Wall -Wextra -Wpedantic -Wconversion \
            -O2 -g -fPIC
LDFLAGS  := -lm
AR       := ar
ARFLAGS  := rcs

# Directories
SRC_DIR  := src
INC_DIR  := include
TST_DIR  := tests
EXM_DIR  := examples
BLD_DIR  := build

# Source files
SRC_C    := $(wildcard $(SRC_DIR)/*.c)
SRC_OBJ  := $(SRC_C:$(SRC_DIR)/%.c=$(BLD_DIR)/%.o)

# Test files
TST_C    := $(wildcard $(TST_DIR)/*.c)
TST_BIN  := $(TST_C:$(TST_DIR)/%.c=$(BLD_DIR)/%.test)

# Example files
EXM_C    := $(wildcard $(EXM_DIR)/*.c)
EXM_BIN  := $(EXM_C:$(EXM_DIR)/%.c=$(BLD_DIR)/%)

# Benchmark files
BENCH_DIR := benches
BENCH_C   := $(wildcard $(BENCH_DIR)/*.c)
BENCH_BIN := $(BENCH_C:$(BENCH_DIR)/%.c=$(BLD_DIR)/%)

# Demo files
DEMO_DIR  := demos
DEMO_C    := $(wildcard $(DEMO_DIR)/*.c)
DEMO_BIN  := $(DEMO_C:$(DEMO_DIR)/%.c=$(BLD_DIR)/%)

# Library
LIB_NAME := libbms
LIB_STATIC := $(BLD_DIR)/$(LIB_NAME).a

# Include flags
INC_FLAGS := -I$(INC_DIR)

# ---------------------------------------------------------------------------
# Top-level targets
# ---------------------------------------------------------------------------

.PHONY: all test examples bench demo clean

all: $(LIB_STATIC) $(TST_BIN) $(EXM_BIN) $(BENCH_BIN) $(DEMO_BIN)
	@echo "=== BMS Build Complete ==="
	@echo "  Library: $(LIB_STATIC)"
	@echo "  Tests:   $(words $(TST_BIN)) built"
	@echo "  Examples: $(words $(EXM_BIN)) built"
	@echo "  Benchmarks: $(words $(BENCH_BIN)) built"
	@echo "  Demos: $(words $(DEMO_BIN)) built"

test: $(TST_BIN)
	@echo "=== Running BMS Tests ==="
	@passed=0; failed=0; \
	for t in $(TST_BIN); do \
		echo "--- $$(basename $$t) ---"; \
		if $$t; then passed=$$((passed+1)); \
		else failed=$$((failed+1)); fi; \
		echo; \
	done; \
	echo "=== Test Summary: $$passed passed, $$failed failed ==="; \
	exit $$failed

examples: $(EXM_BIN)
	@echo "=== BMS Examples Built ==="
	@for e in $(EXM_BIN); do echo "  $$(basename $$e)"; done

bench: $(BENCH_BIN)
	@echo "=== Running BMS Benchmarks ==="
	@for b in $(BENCH_BIN); do echo "--- $$(basename $$b) ---"; $$b; echo; done

demo: $(DEMO_BIN)
	@echo "=== Running BMS Demo ==="
	@for d in $(DEMO_BIN); do echo "--- $$(basename $$d) ---"; $$d; echo; done

clean:
	rm -rf $(BLD_DIR)
	@echo "Cleaned."

# ---------------------------------------------------------------------------
# Build rules
# ---------------------------------------------------------------------------

$(BLD_DIR):
	mkdir -p $(BLD_DIR)

# Compile source files to objects
$(BLD_DIR)/%.o: $(SRC_DIR)/%.c | $(BLD_DIR)
	$(CC) $(CFLAGS) $(INC_FLAGS) -c $< -o $@

# Static library
$(LIB_STATIC): $(SRC_OBJ)
	$(AR) $(ARFLAGS) $@ $^

# Link test executables
$(BLD_DIR)/%.test: $(TST_DIR)/%.c $(LIB_STATIC) | $(BLD_DIR)
	$(CC) $(CFLAGS) $(INC_FLAGS) $< -o $@ -L$(BLD_DIR) -lbms $(LDFLAGS)

# Link example executables (only matches example_* targets)
$(BLD_DIR)/example_%: $(EXM_DIR)/example_%.c $(LIB_STATIC) | $(BLD_DIR)
	$(CC) $(CFLAGS) $(INC_FLAGS) $< -o $@ -L$(BLD_DIR) -lbms $(LDFLAGS)

# Link benchmark executables
$(BLD_DIR)/bench_%: $(BENCH_DIR)/bench_%.c $(LIB_STATIC) | $(BLD_DIR)
	$(CC) $(CFLAGS) $(INC_FLAGS) $< -o $@ -L$(BLD_DIR) -lbms $(LDFLAGS)

# Link demo executables
$(BLD_DIR)/bms_%: $(DEMO_DIR)/bms_%.c $(LIB_STATIC) | $(BLD_DIR)
	$(CC) $(CFLAGS) $(INC_FLAGS) $< -o $@ -L$(BLD_DIR) -lbms $(LDFLAGS)

# ---------------------------------------------------------------------------
# Dependency info
# ---------------------------------------------------------------------------

# Ensure library is built before tests/examples/bench/demo
$(TST_BIN): $(LIB_STATIC)
$(EXM_BIN): $(LIB_STATIC)
$(BENCH_BIN): $(LIB_STATIC)
$(DEMO_BIN): $(LIB_STATIC)

# Help
help:
	@echo "BMS Burner Management System — Build System"
	@echo ""
	@echo "Targets:"
	@echo "  make          — Build all (library + tests + examples + bench + demo)"
	@echo "  make test     — Build and run all tests"
	@echo "  make examples — Build example programs only"
	@echo "  make bench    — Build and run benchmarks"
	@echo "  make demo     — Build and run demo visualization"
	@echo "  make clean    — Remove all build artifacts"
	@echo ""
	@echo "Source:  src/   ($(words $(SRC_C)) files)"
	@echo "Tests:   tests/ ($(words $(TST_C)) files)"
	@echo "Examples: examples/ ($(words $(EXM_C)) files)"
	@echo "Benchmarks: benches/ ($(words $(BENCH_C)) files)"
	@echo "Demos: demos/ ($(words $(DEMO_C)) files)"
