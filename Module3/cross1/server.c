#include "echo.h"

#include <arpa/inet.h>
#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

typedef struct Client {
    struct in_addr ip;
    uint16_t port;
    int count;
    struct Client *next;
} Client;

static Client *find_client(Client *head, struct in_addr ip, uint16_t port)
{
    for (Client *p = head; p != NULL; p = p->next) {
        if (p->ip.s_addr == ip.s_addr && p->port == port)
            return p;
    }
    return NULL;
}

static void remove_client(Client **head, struct in_addr ip, uint16_t port)
{
    Client **p = head;
    while (*p != NULL) {
        if ((*p)->ip.s_addr == ip.s_addr && (*p)->port == port) {
            Client *client = *p;
            *p = client->next;
            free(client);
            return;
        }
        p = &(*p)->next;
    }
}

int main(void)
{
    if (setup_signals() == -1) {
        perror("sigaction");
        return 1;
    }

    int sockfd = socket(AF_INET, SOCK_RAW, IPPROTO_UDP);
    if (sockfd == -1) {
        perror("socket");
        return 1;
    }

    Client *head = NULL;
    struct pollfd fd = { .fd = sockfd, .events = POLLIN };
    int result = 0;
    printf("Server: UDP port %d\n", SERVER_PORT);

    while (!stopped) {
        int ready = poll(&fd, 1, 1000);
        if (ready == -1) {
            if (errno == EINTR)
                continue;
            perror("poll");
            result = 1;
            break;
        }
        if (stopped)
            break;
        if (fd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
            fprintf(stderr, "Ошибка сокета\n");
            result = 1;
            break;
        }
        if (!(fd.revents & POLLIN))
            continue;

        struct in_addr ip;
        uint16_t source_port, dest_port;
        char text[MAX_REPLY + 1];
        int status = receive_message(sockfd, &ip, &source_port, &dest_port, text);
        if (status == -1) {
            perror("recv");
            result = 1;
            break;
        }
        if (status == 0 || dest_port != SERVER_PORT ||
            source_port == 0 || source_port == SERVER_PORT ||
            strlen(text) > MAX_TEXT)
            continue;

        if (strcmp(text, CLOSE_MESSAGE) == 0) {
            remove_client(&head, ip, source_port);
            printf("%s:%u — закрытие, счётчик сброшен\n", inet_ntoa(ip), (unsigned int)source_port);
            continue;
        }

        Client *client = find_client(head, ip, source_port);
        if (client == NULL) {
            client = malloc(sizeof(*client));
            if (client == NULL) {
                perror("malloc");
                result = 1;
                break;
            }
            client->ip = ip;
            client->port = source_port;
            client->count = 0;
            client->next = head;
            head = client;
        }

        client->count++;
        char reply[MAX_REPLY + 1];
        snprintf(reply, sizeof(reply), "%.*s %d", MAX_TEXT, text, client->count);
        if (send_message(sockfd, ip, SERVER_PORT, source_port, reply) == -1) {
            perror("sendto");
            continue;
        }
        printf("%s:%u -> %s\n", inet_ntoa(ip), (unsigned int)source_port, reply);
    }

    while (head != NULL) {
        Client *next = head->next;
        free(head);
        head = next;
    }
    close(sockfd);
    return result;
}
