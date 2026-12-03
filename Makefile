CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wextra -Wpedantic -std=c11
LDFLAGS ?= -lX11 -ldl

SRCS = src/main.c src/history.c src/clipboard_x11.c src/hotkeys.c src/x11_ext.c
OBJS = $(SRCS:.c=.o)

.PHONY: all test clean

all: pycopybox

pycopybox: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDFLAGS)

src/%.o: src/%.c
	$(CC) $(CFLAGS) -Isrc -c $< -o $@

test:
	$(CC) -O1 -g -Wall -Wextra -Wpedantic -std=c11 -fsanitize=address,undefined -Isrc tests/test_history.c src/history.c -o test_history
	./test_history
	$(CC) -O1 -g -Wall -Wextra -Wpedantic -std=c11 -fsanitize=address,undefined -Isrc tests/test_hotkeys.c src/hotkeys.c src/x11_ext.c -o test_hotkeys $(LDFLAGS)
	./test_hotkeys
	rm -f test_history test_hotkeys

clean:
	rm -f $(OBJS) pycopybox test_history test_hotkeys
