CC = gcc
CFLAGS = -Wall -Wextra -Werror -std=c99 -D_POSIX_C_SOURCE=200809L
TARGET = maxmin
OBJECTS = main.o ipc.o producer.o consumer.o

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) $(OBJECTS) -o $(TARGET)

main.o: main.c roles.h
ipc.o: ipc.c ipc.h
producer.o: producer.c roles.h ipc.h
consumer.o: consumer.c roles.h ipc.h

clean:
	rm -f $(TARGET) $(OBJECTS)

.PHONY: all clean
