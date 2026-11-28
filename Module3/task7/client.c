#include "chat.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

static int send_file(int sockfd, const char *name, const char *path)
{
    const char *filename = strrchr(path, '/');
    filename = filename == NULL ? path : filename + 1;

    if (!valid_filename(filename) || strlen(filename) >= MAX_FILENAME) {
        fprintf(stderr, "Неверное имя файла\n");
        return 0;
    }

    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        perror("fopen");
        return 0;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        perror("fseek");
        fclose(file);
        return 0;
    }
    long size = ftell(file);
    if (size < 0 || (unsigned long)size > MAX_FILE_SIZE) {
        fprintf(stderr, "Размер файла должен быть не больше 16 МиБ\n");
        fclose(file);
        return 0;
    }
    if (fseek(file, 0, SEEK_SET) != 0) {
        perror("fseek");
        fclose(file);
        return 0;
    }

    char *data = malloc((size_t)size + 1);
    if (data == NULL) {
        perror("malloc");
        fclose(file);
        return 0;
    }
    if (fread(data, 1, (size_t)size, file) != (size_t)size) {
        fprintf(stderr, "Ошибка чтения файла\n");
        free(data);
        fclose(file);
        return 0;
    }
    fclose(file);

    Header header;
    make_header(&header, FILE_MSG, (uint32_t)size, name, filename);
    int result = send_message(sockfd, &header, data);
    free(data);
    return result;
}

static void save_file(const Message *message)
{
    const Header *header = &message->header;
    static unsigned number = 0;
    char path[MAX_FILENAME + 64];


    snprintf(path, sizeof(path), "received_%ld_%u_%s",(long)getpid(), ++number, header->filename);

    FILE *file = fopen(path, "wb");

    if (file == NULL) {
        perror("fopen");
        return;
    }

    size_t length = ntohl(header->length);
    int error = length > 0 && fwrite(message->data, 1, length, file) != length;
    if (fclose(file) != 0)
        error = 1;

    if (error) {
        fprintf(stderr, "Ошибка сохранения файла\n");
        unlink(path);
    } else {
        printf("[%s] Получен файл: %s (%zu байт)\n", header->name, path, length);
    }
}

static void display_message(const Message *message)
{
    const Header *header = &message->header;
    uint32_t type = ntohl(header->type);

    if (type == JOIN)
        printf("[Чат] Присоединился %s\n", header->name);
    else if (type == LEAVE)
        printf("[Чат] %s вышел из сети\n", header->name);
    else if (type == MSG)
        printf("[%s] %s\n", header->name, message->data);
    else if (type == FILE_MSG)
        save_file(message);
}

int main(int argc, char *argv[])
{
    if (argc != 3 || argv[2][0] == '\0' || strlen(argv[2]) >= MAX_NAME) {
        fprintf(stderr, "Использование: %s <IP сервера> <имя>\n", argv[0]);
        return 1;
    }
    const char *name = argv[2];

    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd == -1) {
        perror("socket");
        return 1;
    }

    struct sockaddr_in server = {0};
    server.sin_family = AF_INET;
    server.sin_port = htons(CHAT_PORT);
    if (inet_pton(AF_INET, argv[1], &server.sin_addr) != 1) {
        fprintf(stderr, "Неверный IPv4-адрес сервера\n");
        close(sockfd);
        return 1;
    }

    if (connect(sockfd, (struct sockaddr *)&server, sizeof(server)) == -1) {
        perror("connect");
        close(sockfd);
        return 1;
    }

    Header header;
    make_header(&header, JOIN, 0, name, "");
    if (send_message(sockfd, &header, NULL) == -1) {
        perror("send");
        close(sockfd);
        return 1;
    }

    printf("Вы в чате как %s\n", name);
    printf("Введите сообщение, /file <путь> для отправки файла или /exit\n");

    Message message = {0};
    int result = 0;
    while (1) {
        fd_set ready;
        FD_ZERO(&ready);
        FD_SET(STDIN_FILENO, &ready);
        FD_SET(sockfd, &ready);

        int count = select(sockfd + 1, &ready, NULL, NULL, NULL);
        if (count == -1) {
            if (errno == EINTR)
                continue;
            perror("select");
            result = 1;
            break;
        }

        if (FD_ISSET(sockfd, &ready)) {
            int status = receive_message(sockfd, &message);
            if (status == -1) {
                printf("Соединение с сервером закрыто\n");
                break;
            }
            if (status == 1) {
                display_message(&message);
                clear_message(&message);
            }
        }

        if (FD_ISSET(STDIN_FILENO, &ready)) {
            char line[MAX_TEXT];
            if (fgets(line, sizeof(line), stdin) == NULL)
                break;

            line[strcspn(line, "\n")] = '\0';
            if (strcmp(line, "/exit") == 0)
                break;
            if (line[0] == '\0')
                continue;

            int status;
            if (strncmp(line, "/file ", 6) == 0) {
                status = send_file(sockfd, name, line + 6);
            } else {
                make_header(&header, MSG, (uint32_t)strlen(line), name, "");
                status = send_message(sockfd, &header, line);
            }

            if (status == -1) {
                perror("send");
                result = 1;
                break;
            }
        }
    }

    clear_message(&message);
    close(sockfd);
    return result;
}
