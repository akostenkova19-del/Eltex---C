CC = gcc
CFLAGS = -Wall -Wextra -Werror -std=c99 -D_POSIX_C_SOURCE=200809L

all: server client

server: server.o echo.o
	$(CC) server.o echo.o -o server

client: client.o echo.o
	$(CC) client.o echo.o -o client

server.o client.o echo.o: echo.h

clean:
	rm -f server client *.o

.PHONY: all clean
