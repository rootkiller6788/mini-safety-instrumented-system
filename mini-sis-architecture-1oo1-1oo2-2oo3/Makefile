CC = gcc
CFLAGS = -Wall -Wextra -Wno-unused-parameter -Wno-misleading-indentation -std=c11 -O2 -Iinclude
LDFLAGS = -lm
SRC = $(wildcard src/*.c)
OBJ = $(SRC:.c=.o)
TARGET = libsisarch.a
TEST_SRC = tests/test_sis_arch.c
TEST_EXE = tests/test_sis_arch.exe

.PHONY: all test clean examples

all: $(TARGET)

$(TARGET): $(OBJ)
	ar rcs $@ $^

src/%.o: src/%.c include/*.h
	$(CC) $(CFLAGS) -c -o $@ $<

$(TEST_EXE): $(TEST_SRC) $(OBJ)
	$(CC) $(CFLAGS) -o $@ $< $(OBJ) $(LDFLAGS)

test: $(TEST_EXE)
	./$(TEST_EXE)

clean:
	rm -f src/*.o $(TARGET) tests/*.exe examples/*.exe
