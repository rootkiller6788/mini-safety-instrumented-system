# Makefile — mini-fire-gas-fgs-system
# Reference: NFPA 72:2022, NFPA 15:2022, ISA TR 84.00.07:2018, EN 54
# Compiler: gcc (MinGW / Linux)

CC      := gcc
CFLAGS  := -std=c99 -Wall -Wextra -pedantic -O2
INCLUDE := -I./include
LDFLAGS := -lm

SRC_DIR := src
EXAMPLES_DIR := examples
TESTS_DIR := tests

SRC_FILES := $(SRC_DIR)/fgs_detector.c \
             $(SRC_DIR)/fgs_voting.c \
             $(SRC_DIR)/fgs_alarm.c \
             $(SRC_DIR)/fgs_suppression.c \
             $(SRC_DIR)/fgs_cause_effect.c \
             $(SRC_DIR)/fgs_coverage.c \
             $(SRC_DIR)/fgs_dispersion.c \
             $(SRC_DIR)/fgs_response.c \
             $(SRC_DIR)/fgs_system.c \
             $(SRC_DIR)/fgs_risk.c

OBJ_FILES := $(SRC_FILES:.c=.o)

EXAMPLE_FILES := $(EXAMPLES_DIR)/example_gas_detection_response \
                 $(EXAMPLES_DIR)/example_fire_suppression \
                 $(EXAMPLES_DIR)/example_fgs_coverage_analysis

TEST_MAIN := $(TESTS_DIR)/test_fgs

.PHONY: all
all: $(EXAMPLE_FILES) $(TEST_MAIN)

$(SRC_DIR)/%.o: $(SRC_DIR)/%.c include/*.h
	$(CC) $(CFLAGS) $(INCLUDE) -c $< -o $@

$(EXAMPLES_DIR)/%: $(EXAMPLES_DIR)/%.c $(OBJ_FILES)
	$(CC) $(CFLAGS) $(INCLUDE) $< $(OBJ_FILES) -o $@ $(LDFLAGS)

$(TEST_MAIN): $(TESTS_DIR)/test_fgs.c $(OBJ_FILES)
	$(CC) $(CFLAGS) $(INCLUDE) $< $(OBJ_FILES) -o $@ $(LDFLAGS)

.PHONY: test
test: $(TEST_MAIN)
	./$(TEST_MAIN)

.PHONY: examples
examples: $(EXAMPLE_FILES)
	./$(EXAMPLES_DIR)/example_gas_detection_response
	./$(EXAMPLES_DIR)/example_fire_suppression
	./$(EXAMPLES_DIR)/example_fgs_coverage_analysis

.PHONY: clean
clean:
	rm -f $(SRC_DIR)/*.o
	rm -f $(EXAMPLES_DIR)/example_gas_detection_response
	rm -f $(EXAMPLES_DIR)/example_fire_suppression
	rm -f $(EXAMPLES_DIR)/example_fgs_coverage_analysis
	rm -f $(TESTS_DIR)/test_fgs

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
