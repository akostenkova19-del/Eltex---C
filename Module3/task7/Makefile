CC = gcc
CFLAGS = -Wall -Wextra -Werror -std=c99 -D_POSIX_C_SOURCE=200809L

all: server client

server: server.o chat.o
	$(CC) server.o chat.o -o server

client: client.o chat.o
	$(CC) client.o chat.o -o client

server.o: server.c chat.h
client.o: client.c chat.h
chat.o: chat.c chat.h

clean:
	rm -f server client *.o

.PHONY: all clean
