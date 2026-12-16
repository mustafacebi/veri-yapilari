CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -O2
SRCDIR  = src

# Veri yapıları + çekirdek + CSV (main.c hariç): test ve bench de bunları kullanır.
LIB_SRC = $(SRCDIR)/containers.c $(SRCDIR)/interval_tree.c $(SRCDIR)/graph.c \
          $(SRCDIR)/sort.c $(SRCDIR)/reservlib.c $(SRCDIR)/csv.c
HEADERS = $(wildcard $(SRCDIR)/*.h)

.PHONY: all test bench asan clean

all: reservlib

reservlib: $(SRCDIR)/main.c $(LIB_SRC) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ $(SRCDIR)/main.c $(LIB_SRC)

test_reservlib: tests/test_main.c $(LIB_SRC) $(HEADERS)
	$(CC) $(CFLAGS) -I$(SRCDIR) -o $@ tests/test_main.c $(LIB_SRC) -lm

test: test_reservlib
	./test_reservlib

bench_reservlib: bench/bench.c $(LIB_SRC) $(HEADERS)
	$(CC) $(CFLAGS) -I$(SRCDIR) -o $@ bench/bench.c $(LIB_SRC) -lm

bench: bench_reservlib
	./bench_reservlib

# Bellek hatası denetimi (AddressSanitizer + UndefinedBehaviorSanitizer)
asan: tests/test_main.c $(SRCDIR)/main.c $(LIB_SRC) $(HEADERS)
	$(CC) -std=c11 -Wall -Wextra -g -fsanitize=address,undefined -I$(SRCDIR) -o test_asan tests/test_main.c $(LIB_SRC) -lm
	$(CC) -std=c11 -Wall -Wextra -g -fsanitize=address,undefined -o reservlib_asan $(SRCDIR)/main.c $(LIB_SRC)
	./test_asan
	./reservlib_asan --demo > /dev/null
	@echo "asan: bellek hatası bulunmadı"

clean:
	rm -rf reservlib test_reservlib bench_reservlib test_asan reservlib_asan *.dSYM
