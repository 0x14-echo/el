# el — 0x14 ekosistemi çekirdek düzeyinde girdi sürücüsü
CC      := gcc
CFLAGS  := -std=c11 -O2 -Wall -Wextra -Werror -pedantic -D_POSIX_C_SOURCE=200809L
ASAN_FL := -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer

KAYNAKLAR := src/main.c src/el_proto.c src/el_uinput.c

.PHONY: all asan test clean

all: el

el: $(KAYNAKLAR) src/el.h
	$(CC) $(CFLAGS) -o $@ $(KAYNAKLAR)

asan: $(KAYNAKLAR) src/el.h
	$(CC) $(CFLAGS) $(ASAN_FL) -o el-asan $(KAYNAKLAR)

tests/test_proto: tests/test_proto.c src/el_proto.c src/el.h
	$(CC) $(CFLAGS) $(ASAN_FL) -o $@ tests/test_proto.c src/el_proto.c

test: tests/test_proto
	./tests/test_proto

clean:
	rm -f el el-asan tests/test_proto *.o
