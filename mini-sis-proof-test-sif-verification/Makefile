# Makefile — mini-sis-proof-test-sif-verification
# Reference: IEC 61508-6:2010, IEC 61511-1:2016

CC      := gcc
CFLAGS  := -std=c99 -Wall -Wextra -pedantic -O2
INCLUDE := -I./include
LDFLAGS := -lm

SRC_DIR     := src
EXAMPLES_DIR := examples
TESTS_DIR   := tests

SRC_FILES := $(SRC_DIR)/sis_prooftest.c \
             $(SRC_DIR)/sis_sif_verify.c \
             $(SRC_DIR)/sis_prooftest_optimize.c \
             $(SRC_DIR)/sis_pst_partial_stroke.c \
             $(SRC_DIR)/sis_prooftest_coverage.c \
             $(SRC_DIR)/sis_verification_report.c

OBJ_FILES := $(SRC_FILES:.c=.o)

EXAMPLE_TARGETS := $(EXAMPLES_DIR)/example_proof_test_interval \
                   $(EXAMPLES_DIR)/example_sif_verification \
                   $(EXAMPLES_DIR)/example_pst_analysis

TEST_MAIN := $(TESTS_DIR)/test_sis_prooftest

.PHONY: all
all: $(OBJ_FILES) $(EXAMPLE_TARGETS) $(TEST_MAIN)

$(SRC_DIR)/%.o: $(SRC_DIR)/%.c include/*.h
	$(CC) $(CFLAGS) $(INCLUDE) -c $< -o $@

$(EXAMPLES_DIR)/%: $(EXAMPLES_DIR)/%.c $(OBJ_FILES)
	$(CC) $(CFLAGS) $(INCLUDE) $< $(OBJ_FILES) -o $@ $(LDFLAGS)

$(TEST_MAIN): $(TESTS_DIR)/test_sis_prooftest.c $(OBJ_FILES)
	$(CC) $(CFLAGS) $(INCLUDE) $< $(OBJ_FILES) -o $@ $(LDFLAGS)

.PHONY: test
test: $(TEST_MAIN)
	./$(TEST_MAIN)

.PHONY: examples
examples: $(EXAMPLE_TARGETS)
	./$(EXAMPLES_DIR)/example_proof_test_interval
	./$(EXAMPLES_DIR)/example_sif_verification
	./$(EXAMPLES_DIR)/example_pst_analysis

.PHONY: clean
clean:
	rm -f $(SRC_DIR)/*.o
	rm -f $(EXAMPLES_DIR)/example_proof_test_interval $(EXAMPLES_DIR)/example_sif_verification $(EXAMPLES_DIR)/example_pst_analysis
	rm -f $(TESTS_DIR)/test_sis_prooftest
	rm -f $(EXAMPLES_DIR)/*.exe $(TESTS_DIR)/*.exe

.PHONY: count
count:
	@echo "include/ lines:"
	@find include/ -name "*.h" -exec cat {} + 2>/dev/null | wc -l
	@echo "src/ lines (C):"
	@find src/ -name "*.c" -exec cat {} + 2>/dev/null | wc -l
	@echo "Total include+src:"
	@find . -path "*/include/*.h" -o -path "*/src/*.c" | xargs cat 2>/dev/null | wc -l
