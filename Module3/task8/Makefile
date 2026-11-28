CC = gcc
CFLAGS = -Wall -Wextra -Werror -std=c99 -D_POSIX_C_SOURCE=200809L

all: udp_capture

udp_capture: main.c
	$(CC) $(CFLAGS) main.c -o udp_capture

clean:
	rm -f udp_capture

.PHONY: all clean
