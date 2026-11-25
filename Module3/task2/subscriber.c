#include "roles.h"
#include "ipc.h"
#include "stop.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/msg.h>
#include <sys/ipc.h>
#include <unistd.h>

static int read_publication(int queue, pid_t pid)
{
    Message message;
    ssize_t received = msgrcv(queue, &message, sizeof message.text - 1, (long)pid, IPC_NOWAIT | MSG_NOERROR);
    if (received == -1)
        return -1;

    message.text[received] = '\0';

    Request request;
    if (parse_request(message.text, &request) &&
        request.payload != NULL &&
        strcmp(request.command, "send") == 0) {
        printf("[%s] издатель %ld: %s\n", request.topic, (long)request.pid, request.payload);
    }

    return 0;
}

static int notify_broker(int queue, pid_t pid, const char *topic, bool subscribing)
{
    Message message;
    make_request(&message, subscribing ? "subscribe" : "unsubscribe", pid, topic, NULL);

    while (1) {
        if (subscribing && stop_requested())
            return 0;

        if (msgsnd(queue, &message, strlen(message.text) + 1, IPC_NOWAIT) == 0)
            return 1;

        const char *operation = "Подписчик: msgsnd";

        if (errno == EAGAIN) {
            if (read_publication(queue, pid) == 0)
                continue;

            operation = "Подписчик: msgrcv";

            if (errno == ENOMSG) {
                sleep(1);
                continue;
            }
        }

        if (queue_unavailable(errno))
            return 0;

        if (errno == EINTR)
            continue;

        perror(operation);
        return -1;
    }
}

static int receive_publications(int queue, pid_t pid)
{
    while (!stop_requested()) {
        if (read_publication(queue, pid) == 0)
            continue;

        if (errno == ENOMSG || errno == EINTR) {
            sleep(1);
        } else if (queue_unavailable(errno)) {
            break;
        } else {
            perror("Подписчик: msgrcv");
            return EXIT_FAILURE;
        }
    }
    return EXIT_SUCCESS;
}

int run_subscriber(int topic_count, char *topics[])
{
    key_t key = ftok(QUEUE_KEY_PATH, QUEUE_PROJECT_ID);
    if (key == (key_t)-1) {
        perror("ftok");
        return EXIT_FAILURE;
    }
    int queue = msgget(key, 0);
    if (queue == -1) {
        perror("Подписчик: msgget");
        return EXIT_FAILURE;
    }

    pid_t pid = getpid();
    int subscribed = 0;
    int result = EXIT_SUCCESS;
    while (subscribed < topic_count) {
        int status = notify_broker(queue, pid, topics[subscribed], true);
        if (status <= 0) {
            if (status == -1)
                result = EXIT_FAILURE;
            break;
        }

        printf("Запрошена подписка на тему: %s\n", topics[subscribed]);

        ++subscribed;
    }

    if (subscribed == topic_count)
        result = receive_publications(queue, pid);

    for (int i = 0; i < subscribed; ++i) {
        int status = notify_broker(queue, pid, topics[i], false);
        if (status <= 0) {
            if (status == -1)
                result = EXIT_FAILURE;
            break;
        }
    }
    return result;
}