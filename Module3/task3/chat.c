#include "chat.h"
#include "queues.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

#define TEXT_PRIORITY 1U
#define STOP_PRIORITY 0U

static volatile sig_atomic_t stopping;

static void handle_sigint(int signal_number)
{
    (void)signal_number;
    stopping = 1;
}

static int chat_loop(const ChatQueues *queues)
{
    char incoming[MESSAGE_SIZE + 1];
    char outgoing[MESSAGE_SIZE];
    ssize_t pending = 0;

    while (!stopping) {
        bool progress = false;
        unsigned priority;
        ssize_t length = mq_receive(queues->incoming, incoming, MESSAGE_SIZE, &priority);

        if (length >= 0) {
            if (priority == STOP_PRIORITY) {
                printf("Собеседник завершил работу.\n");
                return 0;
            }

            incoming[length] = '\0';
            printf("Собеседник: %s", incoming);

            if (length == 0 || incoming[length - 1] != '\n')
                printf("\n");

            progress = true;
        } else if (errno != EAGAIN && errno != EINTR) {
            return -1;
        }

        if (stopping)
            break;

        if (pending == 0) {
            pending = read(STDIN_FILENO, outgoing, sizeof outgoing);

            if (pending == 0)
                break;

            if (pending == -1) {
                if (errno != EAGAIN && errno != EINTR)
                    return -1;
                pending = 0;
            } else {
                progress = true;
            }
        }

        if (pending > 0 && !stopping) {
            struct mq_attr attributes;
            if (mq_getattr(queues->outgoing, &attributes) == -1)
                return -1;

            if (attributes.mq_curmsgs < attributes.mq_maxmsg - 1) {
                if (mq_send(queues->outgoing, outgoing, (size_t)pending, TEXT_PRIORITY) == 0) {
                    pending = 0;
                    progress = true;
                } else if (errno != EAGAIN && errno != EINTR) {
                    return -1;
                }
            }
        }

        if (!progress && !stopping)
            sleep(1);
    }

    const char stop_message[] = "end";
    return mq_send(queues->outgoing, stop_message, sizeof stop_message, STOP_PRIORITY);
}

static int exchange(const ChatQueues *queues)
{
    int original_flags = fcntl(STDIN_FILENO, F_GETFL);
    if (original_flags == -1)
        return -1;

    if (fcntl(STDIN_FILENO, F_SETFL, original_flags | O_NONBLOCK) == -1)
        return -1;

    int result = chat_loop(queues);
    int error = errno;

    if (fcntl(STDIN_FILENO, F_SETFL, original_flags) == -1 && result == 0)
        return -1;

    errno = error;
    return result;
}

int run_chat(const char *name)
{
    struct sigaction action = {0};
    action.sa_handler = handle_sigint;
    sigemptyset(&action.sa_mask);

    if (sigaction(SIGINT, &action, NULL) == -1)
        return -1;

    ChatQueues queues;
    if (open_chat_queues(&queues, name) == -1)
        return -1;

    printf("Приём: %s. Отправка: %s.\n",
           queues.creator ? queues.first_name : queues.second_name,
           queues.creator ? queues.second_name : queues.first_name);
    printf("Вводите сообщения. Для выхода нажмите Ctrl+C.\n");

    int result = exchange(&queues);
    int error = errno;

    if (close_chat_queues(&queues) == -1 && result == 0)
        return -1;

    errno = error;
    return result;
}