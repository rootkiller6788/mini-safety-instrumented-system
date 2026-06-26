# Makefile — mini-iec61508-functional-safety
# Reference: IEC 61508:2010 (all parts)
# Compiler: gcc (MinGW / Linux)

CC      := gcc
CFLAGS  := -std=c99 -Wall -Wextra -pedantic -O2
INCLUDE := -I./include
LDFLAGS := -lm

SRC_DIR := src
EXAMPLES_DIR := examples
TESTS_DIR := tests

SRC_FILES := $(SRC_DIR)/iec61508_sil.c \
             $(SRC_DIR)/iec61508_sif.c \
             $(SRC_DIR)/iec61508_voting.c \
             $(SRC_DIR)/iec61508_pfd.c \
             $(SRC_DIR)/iec61508_diagnostics.c \
             $(SRC_DIR)/iec61508_markov.c \
             $(SRC_DIR)/iec61508_lifecycle.c \
             $(SRC_DIR)/iec61508_common_cause.c \
             $(SRC_DIR)/iec61508_prooftest.c \
             $(SRC_DIR)/iec61508_fta.c \
             $(SRC_DIR)/iec61508_uncertainty.c \
             $(SRC_DIR)/iec61508_safety_requirement.c

OBJ_FILES := $(SRC_FILES:.c=.o)

EXAMPLE_FILES := $(EXAMPLES_DIR)/example_sil_verification \
                 $(EXAMPLES_DIR)/example_voting_analysis \
                 $(EXAMPLES_DIR)/example_proof_test_optimization

TEST_MAIN := $(TESTS_DIR)/test_iec61508

.PHONY: all
all: $(EXAMPLE_FILES) $(TEST_MAIN)

$(SRC_DIR)/%.o: $(SRC_DIR)/%.c include/*.h
	$(CC) $(CFLAGS) $(INCLUDE) -c $< -o $@

$(EXAMPLES_DIR)/%: $(EXAMPLES_DIR)/%.c $(OBJ_FILES)
	$(CC) $(CFLAGS) $(INCLUDE) $< $(OBJ_FILES) -o $@ $(LDFLAGS)

$(TEST_MAIN): $(TESTS_DIR)/test_iec61508.c $(OBJ_FILES)
	$(CC) $(CFLAGS) $(INCLUDE) $< $(OBJ_FILES) -o $@ $(LDFLAGS)

.PHONY: test
test: $(TEST_MAIN)
	./$(TEST_MAIN)

.PHONY: examples
examples: $(EXAMPLE_FILES)
	./$(EXAMPLES_DIR)/example_sil_verification
	./$(EXAMPLES_DIR)/example_voting_analysis
	./$(EXAMPLES_DIR)/example_proof_test_optimization

.PHONY: clean
clean:
	rm -f $(SRC_DIR)/*.o
	rm -f $(EXAMPLES_DIR)/example_sil_verification
	rm -f $(EXAMPLES_DIR)/example_voting_analysis
	rm -f $(EXAMPLES_DIR)/example_proof_test_optimization
	rm -f $(TESTS_DIR)/test_iec61508

.PHONY: count
count:
	@echo "include/ lines:"
	@find include/ -name "*.h" -exec cat {} + | wc -l
	@echo "src/ lines (C):"
	@find src/ -name "*.c" -exec cat {} + | wc -l
	@echo "src/ lines (Lean):"
	@find src/ -name "*.lean" -exec cat {} + | wc -l
	@echo "tests/ lines:"
	@find tests/ -name "*.c" -exec cat {} + | wc -l
	@echo "examples/ lines:"
	@find examples/ -name "*.c" -exec cat {} + | wc -l
