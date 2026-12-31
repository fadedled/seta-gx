# Host tests for the parts of Seta GX that do not need a Wii.
CC ?= cc
CFLAGS ?= -O2 -g -Wall -Wextra -fsanitize=address,undefined

all: cuesheet_test
	./cuesheet_test

cuesheet_test: cuesheet_test.c ../src/cuesheet.c ../src/cuesheet.h
	$(CC) $(CFLAGS) -o $@ cuesheet_test.c ../src/cuesheet.c

clean:
	rm -f cuesheet_test
	rm -rf cuesheet_test.dSYM

.PHONY: all clean
