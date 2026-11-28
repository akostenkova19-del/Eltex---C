#include "chat.h"

#include <arpa/inet.h>
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

/* Each client has its own input message and pending output bytes. */
typedef struct {
    char name[MAX_NAME];
    Message input;
    char *output;
    size_t output_size;
    size_t output_sent;
} Client;

/* Put a message in a client's output buffer, without blocking on send(). */
static int queue_message(struct pollfd *fd, Client *client,
                         const Header *header, const void *data)
{
    size_t length = ntohl(header->length);
    size_t pending = client->output_size - client->output_sent;
    size_t total = pending + sizeof(*header) + length;

    if (total > MAX_PENDING)
        return -1;

    if (pending > 0 && client->output_sent > 0)
        memmove(client->output, client->output + client->output_sent, pending);

    client->output_size = pending;
    client->output_sent = 0;

    char *buffer = realloc(client->output, total);
    if (buffer == NULL)
        return -1;

    client->output = buffer;
    memcpy(buffer + pending, header, sizeof(*header));
    if (length > 0)
        memcpy(buffer + pending + sizeof(*header), data, length);

    client->output_size = total;
    client->output_sent = 0;
    fd->events |= POLLOUT;
    return 0;
}

static void broadcast(struct pollfd fds[], Client clients[], int except,
                      const Header *header, const void *data)
{
    for (int i = 1; i <= MAX_CLIENTS; i++) {
        if (fds[i].fd == -1 || i == except || clients[i].name[0] == '\0')
            continue;

        if (queue_message(&fds[i], &clients[i], header, data) == -1) {
            /* A client that cannot keep up must not stop the whole server. */
            shutdown(fds[i].fd, SHUT_RDWR);
        }
    }
}

static void disconnect_client(struct pollfd fds[], Client clients[], int i)
{
    Header header;
    int joined = clients[i].name[0] != '\0';
    if (joined)
        make_header(&header, LEAVE, 0, clients[i].name, "");

    close(fds[i].fd);
    fds[i].fd = -1;
    fds[i].events = 0;
    clear_message(&clients[i].input);
    free(clients[i].output);
    memset(&clients[i], 0, sizeof(clients[i]));

    if (joined) {
        printf("[Чат] %s вышел из сети\n", header.name);
        broadcast(fds, clients, i, &header, NULL);
    }
}

static int process_message(struct pollfd fds[], Client clients[], int i)
{
    Client *client = &clients[i];
    Header *header = &client->input.header;
    uint32_t type = ntohl(header->type);

    if (client->name[0] == '\0') {
        if (type != JOIN)
            return -1;
        strcpy(client->name, header->name);
        printf("[Чат] Присоединился %s\n", client->name);
        broadcast(fds, clients, i, header, NULL);
    } else if (type == MSG || type == FILE_MSG) {
        /* The sender's name is the one registered when connecting. */
        strcpy(header->name, client->name);
        /* A file is sent to every registered client, including its sender. */
        broadcast(fds, clients, type == MSG ? i : -1,
                  header, client->input.data);
    } else {
        return -1;
    }

    return 0;
}

static int send_pending(struct pollfd *fd, Client *client)
{
    size_t pending = client->output_size - client->output_sent;
    if (pending == 0) {
        fd->events &= ~POLLOUT;
        return 0;
    }

    ssize_t n = send(fd->fd, client->output + client->output_sent,
                     pending, MSG_DONTWAIT | MSG_NOSIGNAL);
    if (n == -1 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR))
        return 0;
    if (n <= 0)
        return -1;

    client->output_sent += (size_t)n;
    if (client->output_sent == client->output_size) {
        free(client->output);
        client->output = NULL;
        client->output_size = 0;
        client->output_sent = 0;
        fd->events &= ~POLLOUT;
    }
    return 0;
}

int main(void)
{
    int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener == -1) {
        perror("socket");
        return 1;
    }

    int option = 1;
    if (setsockopt(listener, SOL_SOCKET, SO_REUSEADDR,
                   &option, sizeof(option)) == -1) {
        perror("setsockopt");
        close(listener);
        return 1;
    }

    struct sockaddr_in local = {0};
    local.sin_family = AF_INET;
    local.sin_port = htons(CHAT_PORT);
    local.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(listener, (struct sockaddr *)&local, sizeof(local)) == -1 ||
        listen(listener, MAX_CLIENTS) == -1) {
        perror("bind/listen");
        close(listener);
        return 1;
    }


    struct pollfd fds[MAX_CLIENTS + 1] = {0};
    Client clients[MAX_CLIENTS + 1] = {0};

    fds[0].fd = listener;
    fds[0].events = POLLIN;
    for (int i = 1; i <= MAX_CLIENTS; i++)
        fds[i].fd = -1;

    printf("TCP-сервер запущен, порт %d\n", CHAT_PORT);

    int result = 0;
    while (1) {
        int count = poll(fds, MAX_CLIENTS + 1, -1);
        if (count == -1) {
            if (errno == EINTR)
                continue;
            perror("poll");
            result = 1;
            break;
        }

        if (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
            fprintf(stderr, "Ошибка слушающего сокета\n");
            result = 1;
            break;
        }

        if (fds[0].revents & POLLIN) {
            int fd = accept(listener, NULL, NULL);
            if (fd == -1) {
                if (errno != EINTR)
                    perror("accept");
            } else {
                int i;
                for (i = 1; i <= MAX_CLIENTS; i++) {
                    if (fds[i].fd == -1)
                        break;
                }
                if (i > MAX_CLIENTS) {
                    close(fd);
                } else {
                    fds[i].fd = fd;
                    fds[i].events = POLLIN;
                    fds[i].revents = 0;
                }
            }
        }

        for (int i = 1; i <= MAX_CLIENTS; i++) {
            if (fds[i].fd == -1)
                continue;

            if (fds[i].revents & (POLLIN | POLLHUP)) {
                int status = receive_message(fds[i].fd, &clients[i].input);
                if (status == -1 ||
                    (status == 1 && process_message(fds, clients, i) == -1)) {
                    disconnect_client(fds, clients, i);
                    continue;
                }
                if (status == 1)
                    clear_message(&clients[i].input);
            }

            if ((fds[i].revents & (POLLERR | POLLNVAL)) ||
                ((fds[i].revents & POLLOUT) && send_pending(&fds[i], &clients[i]) == -1)) {
                disconnect_client(fds, clients, i);
            }
        }
    }

    for (int i = 1; i <= MAX_CLIENTS; i++) {
        if (fds[i].fd != -1) {
            close(fds[i].fd);
            clear_message(&clients[i].input);
            free(clients[i].output);
        }
    }
    close(listener);
    return result;
}
