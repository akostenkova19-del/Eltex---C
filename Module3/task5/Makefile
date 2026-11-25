CC = gcc
CFLAGS = -Wall -Wextra -Werror -std=c11 -D_POSIX_C_SOURCE=200809L
LDLIBS = -pthread -lrt
TARGET = ipc_demo
OBJECTS = main.o producer.o consumer.o

all: $(TARGET)

$(TARGET): $(OBJECTS)
	$(CC) $(OBJECTS) -o $(TARGET) $(LDLIBS)

main.o: main.c roles.h
producer.o: producer.c roles.h ipc.h
consumer.o: consumer.c roles.h ipc.h

clean:
	rm -f $(TARGET) $(OBJECTS)

.PHONY: all clean
