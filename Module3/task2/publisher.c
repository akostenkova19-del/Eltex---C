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

int run_publisher(const char *topic)
{
    key_t key = ftok(QUEUE_KEY_PATH, QUEUE_PROJECT_ID);
    if (key == (key_t)-1) {
        perror("Издатель: ftok");
        return EXIT_FAILURE;
    }

    int queue = msgget(key, 0);
    if (queue == -1) {
        perror("Издатель: msgget");
        return EXIT_FAILURE;
    }

    pid_t pid = getpid();
    int number = 1;

    while (!stop_requested()) {
        char payload[64];
        snprintf(payload, sizeof payload, "Сообщение %d", number);

        Message message;
        make_request(&message, "send", pid, topic, payload);
        size_t text_size = strlen(message.text) + 1;

        if (msgsnd(queue, &message, text_size, IPC_NOWAIT) == 0) {
            printf("Отправлено [%s]: %s\n", topic, payload);
            ++number;
            sleep(5);
        } else if (errno == EAGAIN || errno == EINTR) {
            sleep(1);
        } else if (queue_unavailable(errno)) {
            break;
        } else {
            perror("Издатель: msgsnd");
            return EXIT_FAILURE;
        }
    }
    return EXIT_SUCCESS;
}