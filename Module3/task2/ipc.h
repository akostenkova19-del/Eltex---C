#ifndef IPC_H
#define IPC_H

#include <stdbool.h>
#include <sys/types.h>

#define BROKER_TYPE 1L
#define TOPIC_MAX 128
#define MESSAGE_TEXT_SIZE 256
#define QUEUE_KEY_PATH "."
#define QUEUE_PROJECT_ID 'B'

typedef struct {
    long mtype;
    char text[MESSAGE_TEXT_SIZE];
} Message;

typedef struct {
    char *command;
    pid_t pid;
    char *topic;
    char *payload;
} Request;

bool queue_unavailable(int error);
bool valid_topic(const char *topic);
void make_request(Message *message, const char *command, pid_t pid, const char *topic, const char *payload);
bool parse_request(char *text, Request *request);

#endif