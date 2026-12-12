CC ?= x86_64-elf-gcc
ECLIB_INCLUDE ?= ../../ECLib/include
CFLAGS ?= -m64 -std=c11 -O2 -Wall -Wextra -Werror -ffreestanding \
	-fno-builtin -fno-stack-protector -mno-red-zone -Iinclude \
	-I$(ECLIB_INCLUDE)
TEST_CC ?= cc

SOURCES = src/main.c src/process.c src/orphan.c src/credit.c src/service.c
OBJECTS = $(SOURCES:.c=.o)
TEST_SOURCES = src/process.c src/orphan.c src/credit.c src/service.c

.PHONY: all test clean

all: $(OBJECTS)

test: tests/test_syscontrol
	./tests/test_syscontrol

tests/test_syscontrol: tests/test_syscontrol.c $(TEST_SOURCES) include/syscontrol.h
	$(TEST_CC) -std=c11 -Wall -Wextra -Werror -Iinclude \
		-I$(ECLIB_INCLUDE) $< $(TEST_SOURCES) -o $@

src/%.o: src/%.c include/syscontrol.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJECTS) tests/test_syscontrol
