#include "chat.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t stopped = 0;

static void handle_signal(int signal_number)
{
    (void)signal_number;
    stopped = 1;
}

static int send_message(int sockfd, const struct sockaddr_in *address, const char *type, const char *id, const char *name, const char *text)
{
    char packet[PACKET_SIZE];
    int length = snprintf(packet, sizeof(packet), "%s|%s|%s|%s", type, id, name, text);

    if (length < 0 || (size_t)length >= sizeof(packet)) {
        fprintf(stderr, "Сообщение слишком длинное\n");
        return -1;
    }

    if (sendto(sockfd, packet, (size_t)length + 1, 0, (const struct sockaddr *)address, sizeof(*address)) == -1) {
        perror("sendto");
        return -1;
    }

    return 0;
}

static void receive_message(int sockfd, const char *own_id)
{
    char packet[PACKET_SIZE];
    struct sockaddr_in sender;
    socklen_t sender_length = sizeof(sender);

    ssize_t length = recvfrom(sockfd, packet, sizeof(packet) - 1, 0, (struct sockaddr *)&sender, &sender_length);
    if (length == -1) {
        if (errno != EINTR)
            perror("recvfrom");
        return;
    }
    packet[length] = '\0';

    char *type = packet;
    char *id = strchr(type, '|');
    if (id == NULL)
        return;
    *id++ = '\0';

    char *name = strchr(id, '|');
    if (name == NULL)
        return;
    *name++ = '\0';

    char *text = strchr(name, '|');
    if (text == NULL)
        return;
    *text++ = '\0';

    if (strcmp(id, own_id) == 0 || strlen(name) >= MAX_NAME)
        return;

    if (strcmp(type, "JOIN") == 0) {
        char ip[INET_ADDRSTRLEN];
        if (inet_ntop(AF_INET, &sender.sin_addr, ip, sizeof(ip)) == NULL)
            return;
        printf("[Чат] Присоединился %s (%s)\n", name, ip);
    } else if (strcmp(type, "MSG") == 0) {
        printf("[%s] %s\n", name, text);
    } else if (strcmp(type, "LEAVE") == 0) {
        printf("[Чат] %s вышел из сети\n", name);
    }
}

int run_chat(const char *name)
{
    int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd == -1) {
        perror("socket");
        return 1;
    }

    int option = 1;
    if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR,  &option, sizeof(option)) == -1 ||
        setsockopt(sockfd, SOL_SOCKET, SO_BROADCAST, &option, sizeof(option)) == -1) {
        perror("setsockopt");
        close(sockfd);
        return 1;
    }

    struct sockaddr_in local = {0};
    local.sin_family = AF_INET;
    local.sin_port = htons(CHAT_PORT);
    local.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(sockfd, (struct sockaddr *)&local, sizeof(local)) == -1) {
        perror("bind");
        close(sockfd);
        return 1;
    }

    struct sockaddr_in broadcast = {0};
    broadcast.sin_family = AF_INET;
    broadcast.sin_port = htons(CHAT_PORT);
    if (inet_pton(AF_INET, "255.255.255.255", &broadcast.sin_addr) != 1) {
        perror("inet_pton");
        close(sockfd);
        return 1;
    }

    struct sigaction action = {0};
    action.sa_handler = handle_signal;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, NULL) == -1) {
        perror("sigaction");
        close(sockfd);
        return 1;
    }

    char id[64];
    snprintf(id, sizeof(id), "%ld-%ld", (long)time(NULL), (long)getpid());

    if (send_message(sockfd, &broadcast, "JOIN", id, name, "") == -1) {
        close(sockfd);
        return 1;
    }

    printf("Вы в чате как %s. Сообщения отправляются всем участникам.\n", name);
    printf("Введите текст или /exit для выхода (также Ctrl+C).\n");

    int result = 0;
    while (!stopped) {
        fd_set ready;
        FD_ZERO(&ready);
        FD_SET(STDIN_FILENO, &ready);
        FD_SET(sockfd, &ready);

        int maxfd = sockfd > STDIN_FILENO ? sockfd : STDIN_FILENO;
        int count = select(maxfd + 1, &ready, NULL, NULL, NULL);
        if (count == -1) {
            if (errno == EINTR)
                continue;
            perror("select");
            result = 1;
            break;
        }

        if (FD_ISSET(sockfd, &ready))
            receive_message(sockfd, id);

        if (FD_ISSET(STDIN_FILENO, &ready)) {
            char line[MAX_TEXT];
            if (fgets(line, sizeof(line), stdin) == NULL)
                break;

            size_t length = strlen(line);
            if (length > 0 && line[length - 1] == '\n')
                line[length - 1] = '\0';

            if (strcmp(line, "/exit") == 0)
                break;
            if (line[0] == '\0')
                continue;

            if (send_message(sockfd, &broadcast, "MSG", id, name, line) == -1)
                result = 1;
        }
    }

    if (send_message(sockfd, &broadcast, "LEAVE", id, name, "") == -1)
        result = 1;
    if (close(sockfd) == -1) {
        perror("close");
        result = 1;
    }
    return result;
}
