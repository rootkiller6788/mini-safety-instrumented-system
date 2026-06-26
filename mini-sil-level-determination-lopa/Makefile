CC      := gcc
CFLAGS  := -std=c99 -Wall -Wextra -pedantic -O2
INCLUDE := -I./include
LDFLAGS := -lm

SRC_DIR := src
EXAMPLES_DIR := examples
TESTS_DIR := tests

SRC_FILES := $(SRC_DIR)/lopa_ipl.c \
             $(SRC_DIR)/lopa_event.c \
             $(SRC_DIR)/lopa_scenario.c \
             $(SRC_DIR)/lopa_risk.c \
             $(SRC_DIR)/lopa_risk_graph.c \
             $(SRC_DIR)/lopa_calibration.c \
             $(SRC_DIR)/lopa_bowtie.c

OBJ_FILES := $(SRC_FILES:.c=.o)

EXAMPLE_FILES := $(EXAMPLES_DIR)/example_lopa_reactor \
                 $(EXAMPLES_DIR)/example_lopa_tank \
                 $(EXAMPLES_DIR)/example_lopa_furnace

TEST_MAIN := $(TESTS_DIR)/test_lopa

.PHONY: all
all: $(EXAMPLE_FILES) $(TEST_MAIN)

$(SRC_DIR)/%.o: $(SRC_DIR)/%.c include/*.h
	$(CC) $(CFLAGS) $(INCLUDE) -c $< -o $@

$(EXAMPLES_DIR)/%: $(EXAMPLES_DIR)/%.c $(OBJ_FILES)
	$(CC) $(CFLAGS) $(INCLUDE) $< $(OBJ_FILES) -o $@ $(LDFLAGS)

$(TEST_MAIN): $(TESTS_DIR)/test_lopa.c $(OBJ_FILES)
	$(CC) $(CFLAGS) $(INCLUDE) $< $(OBJ_FILES) -o $@ $(LDFLAGS)

.PHONY: test
test: $(TEST_MAIN)
	./$(TEST_MAIN)

.PHONY: examples
examples: $(EXAMPLE_FILES)
	./$(EXAMPLES_DIR)/example_lopa_reactor
	./$(EXAMPLES_DIR)/example_lopa_tank
	./$(EXAMPLES_DIR)/example_lopa_furnace

.PHONY: clean
clean:
	rm -f $(SRC_DIR)/*.o
	rm -f $(EXAMPLES_DIR)/example_lopa_reactor $(EXAMPLES_DIR)/example_lopa_reactor.exe
	rm -f $(EXAMPLES_DIR)/example_lopa_tank $(EXAMPLES_DIR)/example_lopa_tank.exe
	rm -f $(EXAMPLES_DIR)/example_lopa_furnace $(EXAMPLES_DIR)/example_lopa_furnace.exe
	rm -f $(TESTS_DIR)/test_lopa $(TESTS_DIR)/test_lopa.exe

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
