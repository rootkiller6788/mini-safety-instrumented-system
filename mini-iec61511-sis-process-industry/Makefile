# Makefile — mini-iec61511-sis-process-industry
# Reference: IEC 61511-1:2016, IEC 61508-6:2010
# Compiler: gcc (MinGW / Linux)

CC      := gcc
CFLAGS  := -std=c99 -Wall -Wextra -pedantic -O2
INCLUDE := -I./include
LDFLAGS := -lm

SRC_DIR := src
EXAMPLES_DIR := examples
TESTS_DIR := tests

SRC_FILES := $(SRC_DIR)/iec61511_sil.c \
             $(SRC_DIR)/iec61511_sif.c \
             $(SRC_DIR)/iec61511_pfdavg.c \
             $(SRC_DIR)/iec61511_lifecycle.c \
             $(SRC_DIR)/iec61511_lopa.c \
             $(SRC_DIR)/iec61511_voting.c \
             $(SRC_DIR)/iec61511_hazard.c \
             $(SRC_DIR)/iec61511_markov.c

OBJ_FILES := $(SRC_FILES:.c=.o)

EXAMPLE_FILES := $(EXAMPLES_DIR)/example_sif_verification \
                 $(EXAMPLES_DIR)/example_lopa_analysis \
                 $(EXAMPLES_DIR)/example_prooftest_optimization

TEST_MAIN := $(TESTS_DIR)/test_iec61511

.PHONY: all
all: $(EXAMPLE_FILES) $(TEST_MAIN)

$(SRC_DIR)/%.o: $(SRC_DIR)/%.c include/*.h
	$(CC) $(CFLAGS) $(INCLUDE) -c $< -o $@

$(EXAMPLES_DIR)/%: $(EXAMPLES_DIR)/%.c $(OBJ_FILES)
	$(CC) $(CFLAGS) $(INCLUDE) $< $(OBJ_FILES) -o $@ $(LDFLAGS)

$(TEST_MAIN): $(TESTS_DIR)/test_iec61511.c $(OBJ_FILES)
	$(CC) $(CFLAGS) $(INCLUDE) $< $(OBJ_FILES) -o $@ $(LDFLAGS)

.PHONY: test
test: $(TEST_MAIN)
	./$(TEST_MAIN)

.PHONY: examples
examples: $(EXAMPLE_FILES)
	./$(EXAMPLES_DIR)/example_sif_verification
	./$(EXAMPLES_DIR)/example_lopa_analysis
	./$(EXAMPLES_DIR)/example_prooftest_optimization

.PHONY: clean
clean:
	rm -f $(SRC_DIR)/*.o
	rm -f $(EXAMPLE_FILES)
	rm -f $(TEST_MAIN)

.PHONY: count
count:
	@echo "include/ lines:"
	@find include/ -name "*.h" -exec cat {} + | wc -l
	@echo "src/ lines (C):"
	@find src/ -name "*.c" -exec cat {} + | wc -l
	@echo "tests/ lines:"
	@find tests/ -name "*.c" -exec cat {} + | wc -l
	@echo "examples/ lines:"
	@find examples/ -name "*.c" -exec cat {} + | wc -l
