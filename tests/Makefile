# Host tests for the parts of Seta GX that do not need a Wii.
# foo_test.c tests ../src/foo.c.
CC ?= cc
CFLAGS ?= -O2 -g -Wall -Wextra -fsanitize=address,undefined

TESTS := $(patsubst %.c,%,$(wildcard *_test.c))

all: $(TESTS)
	@for t in $(TESTS); do ./$$t || exit 1; done

%_test: %_test.c ../src/%.c ../src/%.h
	$(CC) $(CFLAGS) -o $@ $< ../src/$*.c

clean:
	rm -rf $(TESTS) *.dSYM

.PHONY: all clean
