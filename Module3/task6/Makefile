CC = gcc
CFLAGS = -std=c99 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -Werror

TARGET = udp_chat
OBJECTS = main.o chat.o

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(OBJECTS) -o $(TARGET)

main.o: main.c chat.h
chat.o: chat.c chat.h

clean:
	rm -f $(OBJECTS) $(TARGET)

.PHONY: all clean
