CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -D_POSIX_C_SOURCE=200809L 

TARGET = posix_chat
OBJS = main.o chat.o queues.o

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET) -lrt

main.o: main.c chat.h
	$(CC) $(CFLAGS) -c main.c

chat.o: chat.c chat.h queues.h
	$(CC) $(CFLAGS) -c chat.c

queues.o: queues.c queues.h
	$(CC) $(CFLAGS) -c queues.c

clean:
	rm -f $(OBJS) $(TARGET)
