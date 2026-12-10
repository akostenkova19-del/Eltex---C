#include "echo.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "Вид: %s <IP сервера> <порт клиента>\n", argv[0]);
        return 1;
    }

    struct in_addr server_ip;
    char *end;
    long port = strtol(argv[2], &end, 10);
    if (inet_pton(AF_INET, argv[1], &server_ip) != 1 ||
        *end != '\0' || port < 1 || port > UINT16_MAX || port == SERVER_PORT) {
        fprintf(stderr, "Неверный IP или порт клиента\n");
        return 1;
    }
    uint16_t client_port = (uint16_t)port;

    if (setup_signals() == -1) {
        perror("sigaction");
        return 1;
    }

    int sockfd = socket(AF_INET, SOCK_RAW, IPPROTO_UDP);
    if (sockfd == -1) {
        perror("socket");
        return 1;
    }

    int flags = fcntl(STDIN_FILENO, F_GETFL);
    if (flags == -1 || fcntl(STDIN_FILENO, F_SETFL, flags | O_NONBLOCK) == -1) {
        perror("fcntl");
        close(sockfd);
        return 1;
    }

    struct pollfd fds[2] = {
        { .fd = STDIN_FILENO, .events = POLLIN },
        { .fd = sockfd, .events = POLLIN }
    };
    char line[MAX_TEXT + 1];
    size_t used = 0;
    int too_long = 0;
    int result = 0;

    printf("Сlient: порт %u. Введите сообщение или /exit", (unsigned int)client_port);

    while (!stopped) {
        int ready = poll(fds, 2, 1000);
        if (ready == -1) {
            if (errno == EINTR)
                continue;
            perror("poll");
            result = 1;
            break;
        }
        if (stopped)
            break;
        if (fds[1].revents & (POLLERR | POLLHUP | POLLNVAL)) {
            fprintf(stderr, "Ошибка сокета\n");
            result = 1;
            break;
        }
        if (fds[1].revents & POLLIN) {
            struct in_addr ip;
            uint16_t source_port, dest_port;
            char text[MAX_REPLY + 1];
            int status = receive_message(sockfd, &ip, &source_port, &dest_port, text);
            if (status == -1) {
                perror("recv");
                result = 1;
                break;
            }
            if (status == 1 && ip.s_addr == server_ip.s_addr &&
                source_port == SERVER_PORT && dest_port == client_port)
                printf("Ответ: %s\n", text);
        }

        if (fds[0].revents & (POLLERR | POLLNVAL)) {
            fprintf(stderr, "Ошибка ввода\n");
            result = 1;
            break;
        }
        if (fds[0].revents & (POLLIN | POLLHUP)) {
            char input[MAX_TEXT];
            ssize_t n = read(STDIN_FILENO, input, sizeof(input));
            if (n == -1) {
                if (errno == EINTR || errno == EAGAIN)
                    continue;
                perror("read");
                result = 1;
                break;
            }
            if (n == 0)
                break;

            for (ssize_t i = 0; i < n && !stopped; i++) {
                if (input[i] != '\n') {
                    if (used < MAX_TEXT)
                        line[used++] = input[i];
                    else
                        too_long = 1;
                    continue;
                }
                line[used] = '\0';
                if (too_long) {
                    fprintf(stderr, "Слишком длинное сообщение\n");
                } else if (strcmp(line, CLOSE_MESSAGE) == 0) {
                    stopped = 1;
                } else if (used != 0 &&
                           send_message(sockfd, server_ip, client_port, SERVER_PORT, line) == -1) {
                    perror("sendto");
                }
                used = 0;
                too_long = 0;
            }
        }
    }

    if (send_message(sockfd, server_ip, client_port, SERVER_PORT, CLOSE_MESSAGE) == -1) {
        perror("sendto (закрытие)");
        result = 1;
    }
    if (fcntl(STDIN_FILENO, F_SETFL, flags) == -1) {
        perror("fcntl");
        result = 1;
    }
    close(sockfd);
    return result;
}
