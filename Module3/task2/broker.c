#include "roles.h"
#include "ipc.h"
#include "stop.h"
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/msg.h>
#include <time.h>
#include <unistd.h>

#define RETRY_SEC 1
#define SHUTDOWN_TIMEOUT_SEC 2

typedef struct Registration {
    pid_t pid;
    char topic[TOPIC_MAX + 1];
    struct Registration *next;
} Registration;

typedef struct Delivery {
    Message message;
    struct Delivery *next;
} Delivery;

typedef struct {
    int queue;
    Registration *registrations;
    Delivery *first;
    Delivery *last;
    time_t deadline;
} Broker;

static int register_peer(Broker *broker, pid_t pid, const char *topic)
{
    Registration *previous = NULL;
    Registration *current = broker->registrations;
    bool new_pid = true;

    while (current != NULL && current->pid <= pid) {
        if (current->pid == pid) {
            new_pid = false;

            if (strcmp(current->topic, topic) == 0)
                return 0;
        }

        previous = current;
        current = current->next;
    }

    Registration *entry = malloc(sizeof *entry);
    if (entry == NULL)
        return -1;

    entry->pid = pid;
    strcpy(entry->topic, topic);
    entry->next = current;

    if (previous == NULL)
        broker->registrations = entry;
    else
        previous->next = entry;

    return new_pid;
}

static void discard_deliveries(Broker *broker, long type)
{
    Delivery *previous = NULL;
    Delivery *current = broker->first;

    while (current != NULL) {
        Delivery *next = current->next;

        if (type == 0 || current->message.mtype == type) {
            if (previous == NULL)
                broker->first = next;
            else
                previous->next = next;

            free(current);
        } else {
            previous = current;
        }

        current = next;
    }

    broker->last = previous;
}

static void unregister_peer(Broker *broker, pid_t pid, const char *topic)
{
    Registration *previous = NULL;
    Registration *current = broker->registrations;

    while (current != NULL && current->pid < pid) {
        previous = current;
        current = current->next;
    }

    bool remains = false;

    while (current != NULL && current->pid == pid) {
        Registration *next = current->next;

        if (topic == NULL || strcmp(current->topic, topic) == 0) {
            if (previous == NULL)
                broker->registrations = next;
            else
                previous->next = next;

            free(current);
        } else {
            remains = true;
            previous = current;
        }

        current = next;
    }

    if (!remains) {
        discard_deliveries(broker, (long)pid);

        Message discarded;
        while (msgrcv(broker->queue, &discarded, sizeof discarded.text,
                      (long)pid, IPC_NOWAIT | MSG_NOERROR) >= 0)
            ;
    }
}

static void remove_dead_peers(Broker *broker)
{
    Registration *entry = broker->registrations;
    while (entry) {
        pid_t pid = entry->pid;
        do {
            entry = entry->next;
        } while (entry && entry->pid == pid);

        if (kill(pid, 0) == -1 && errno == ESRCH)
            unregister_peer(broker, pid, NULL);
    }
}

static int dispatch(Broker *broker, const Message *message)
{
    char text[MESSAGE_TEXT_SIZE];
    strcpy(text, message->text);

    Request request;
    if (!parse_request(text, &request) || request.pid == getpid())
        return 0;

    if (strcmp(request.command, "unsubscribe") == 0 && request.payload == NULL) {
        unregister_peer(broker, request.pid, request.topic);
        return 0;
    }

    bool subscribing = strcmp(request.command, "subscribe") == 0 && request.payload == NULL;
    if (!subscribing && (strcmp(request.command, "send") != 0 || request.payload == NULL))
        return 0;

    int added = register_peer(broker, request.pid, subscribing ? request.topic : "");
    if (added == -1)
        return -1;

    if (broker->deadline) {
        if (added == 1)
            kill(request.pid, SIGINT);
        return 0;
    }

    if (subscribing)
        return 0;

    for (Registration *entry = broker->registrations; entry; entry = entry->next) {
        if (strcmp(entry->topic, request.topic) != 0)
            continue;

        Delivery *delivery = malloc(sizeof *delivery);
        if (delivery == NULL)
            return -1;

        *delivery = (Delivery){.message = *message};
        delivery->message.mtype = (long)entry->pid;

        if (broker->last)
            broker->last->next = delivery;
        else
            broker->first = delivery;
        broker->last = delivery;
    }
    return 0;
}

static int flush_deliveries(Broker *broker)
{
    while (broker->first && !stop_requested()) {
        Delivery *delivery = broker->first;
        size_t size = strlen(delivery->message.text) + 1;

        if (msgsnd(broker->queue, &delivery->message, size, IPC_NOWAIT) == -1)
            return errno == EAGAIN || errno == EINTR ? 0 : -1;

        broker->first = delivery->next;
        free(delivery);
    }

    if (!broker->first)
        broker->last = NULL;
    return 0;
}

static void begin_shutdown(Broker *broker)
{
    remove_dead_peers(broker);

    pid_t previous = 0;
    for (Registration *entry = broker->registrations; entry; entry = entry->next) {
        if (entry->pid != previous)
            kill(entry->pid, SIGINT);
        previous = entry->pid;
    }

    discard_deliveries(broker, 0);
    broker->deadline = time(NULL) + SHUTDOWN_TIMEOUT_SEC;
}

static int serve(Broker *broker)
{
    while (1) {
        if (stop_requested() && !broker->deadline)
            begin_shutdown(broker);
        if (broker->deadline && time(NULL) >= broker->deadline)
            return 0;

        Message message = {0};
        ssize_t received = msgrcv(broker->queue, &message, sizeof message.text - 1, BROKER_TYPE, IPC_NOWAIT | MSG_NOERROR);

        if (received >= 0) {
            message.text[received] = '\0';
            if (dispatch(broker, &message) == -1)
                return -1;
        } else if (errno == EINTR) {
            continue;
        } else if (errno != ENOMSG) {
            return -1;
        }

        if (!broker->deadline) {
            if (received == -1)
                remove_dead_peers(broker);
            if (flush_deliveries(broker) == -1)
                return -1;
        } else if (received == -1) {
            struct msqid_ds info;
            if (msgctl(broker->queue, IPC_STAT, &info) == -1)
                return -1;
            if (info.msg_qnum == 0)
                return 0;
        }

        if (received == -1)
            sleep(RETRY_SEC);
    }
}

int run_broker(void)
{
    key_t key = ftok(QUEUE_KEY_PATH, QUEUE_PROJECT_ID);
    if (key == (key_t)-1) {
        perror("ftok");
        return EXIT_FAILURE;
    }

    Broker broker = {.queue = msgget(key, IPC_CREAT | IPC_EXCL | 0600)};
    if (broker.queue == -1) {
        if (errno == EEXIST)
            fprintf(stderr, "Очередь уже существует. Второй брокер не запущен.\n");
        else
            perror("Брокер: msgget");
        return EXIT_FAILURE;
    }

    printf("Брокер запущен. PID: %ld, ID очереди: %d\n", (long)getpid(), broker.queue);

    int result = EXIT_SUCCESS;
    if (serve(&broker) == -1 && !queue_unavailable(errno)) {
        perror("Брокер");
        result = EXIT_FAILURE;
    }

    if (!broker.deadline)
        begin_shutdown(&broker);
    if (msgctl(broker.queue, IPC_RMID, NULL) == -1 && !queue_unavailable(errno)) {
        perror("Брокер: msgctl(IPC_RMID)");
        result = EXIT_FAILURE;
    }

    while (broker.registrations) {
        Registration *entry = broker.registrations;
        broker.registrations = entry->next;
        free(entry);
    }
    return result;
}