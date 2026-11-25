CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -D_POSIX_C_SOURCE=200809L 

TARGET = pubsub
OBJS = main.o broker.o publisher.o subscriber.o ipc.o stop.o

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(OBJS) -o $(TARGET)

main.o: main.c roles.h ipc.h stop.h
	$(CC) $(CFLAGS) -c main.c

broker.o: broker.c roles.h ipc.h stop.h
	$(CC) $(CFLAGS) -c broker.c

publisher.o: publisher.c roles.h ipc.h stop.h
	$(CC) $(CFLAGS) -c publisher.c

subscriber.o: subscriber.c roles.h ipc.h stop.h
	$(CC) $(CFLAGS) -c subscriber.c

ipc.o: ipc.c ipc.h
	$(CC) $(CFLAGS) -c ipc.c

stop.o: stop.c stop.h
	$(CC) $(CFLAGS) -c stop.c

clean:
	rm -f $(OBJS) $(TARGET)