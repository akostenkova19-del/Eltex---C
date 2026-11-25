#ifndef QUEUES_H
#define QUEUES_H

#include <mqueue.h>
#include <stdbool.h>

#define QUEUE_NAME_SIZE 256
#define MESSAGE_SIZE 256

typedef struct {
    char first_name[QUEUE_NAME_SIZE];
    char second_name[QUEUE_NAME_SIZE];
    mqd_t incoming;
    mqd_t outgoing;
    bool creator;
} ChatQueues;

int open_chat_queues(ChatQueues *queues, const char *name);
int close_chat_queues(const ChatQueues *queues);

#endif
