CC      = gcc
CFLAGS  = -std=c17 -Wall -Wextra -Wpedantic -Iinclude
SRC     = $(wildcard src/*.c)
LIBSRC  = $(filter-out src/main.c,$(SRC))
SAN     = -fsanitize=address,undefined -fno-omit-frame-pointer -g

all: restaurant

restaurant: $(SRC) $(wildcard include/*.h)
	$(CC) $(CFLAGS) -O2 $(SRC) -o restaurant

test: tests/test_main.c $(LIBSRC) $(wildcard include/*.h)
	$(CC) $(CFLAGS) $(SAN) tests/test_main.c $(LIBSRC) -o tests/run_tests
	./tests/run_tests

asan: $(SRC)
	$(CC) $(CFLAGS) $(SAN) $(SRC) -o restaurant_asan

demo: restaurant
	./restaurant --demo

clean:
	rm -rf restaurant restaurant_asan tests/run_tests tests/tmp_data tests/tmp_reports data_demo
