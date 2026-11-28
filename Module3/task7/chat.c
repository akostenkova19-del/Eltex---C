#include "chat.h"

#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>

void make_header(Header *header, uint32_t type, uint32_t length, const char *name, const char *filename)
{
    memset(header, 0, sizeof(*header));
    header->type = htonl(type);
    header->length = htonl(length);
    snprintf(header->name, sizeof(header->name), "%s", name);
    snprintf(header->filename, sizeof(header->filename), "%s", filename);
}

int valid_filename(const char *name)
{
    return name[0] != '\0' && strcmp(name, ".") != 0 && strcmp(name, "..") != 0 && strchr(name, '/') == NULL;
}

static int valid_header(const Header *header)
{
    uint32_t type = ntohl(header->type);
    uint32_t length = ntohl(header->length);

    if (memchr(header->name, '\0', MAX_NAME) == NULL ||
        memchr(header->filename, '\0', MAX_FILENAME) == NULL ||
        header->name[0] == '\0')
        return 0;

    if (type == JOIN || type == LEAVE)
        return length == 0;
    if (type == MSG)
        return length > 0 && length < MAX_TEXT;
    if (type == FILE_MSG)
        return length <= MAX_FILE_SIZE && valid_filename(header->filename);

    return 0;
}

int receive_message(int fd, Message *message)
{
    if (message->header_read < sizeof(Header)) {
        ssize_t n = recv(fd, (char *)&message->header + message->header_read, sizeof(Header) - message->header_read, MSG_DONTWAIT);
        if (n == 0)
            return -1;
        if (n == -1) {
            if (errno == EAGAIN || errno == EINTR)
                return 0;
            return -1;
        }

        message->header_read += (size_t)n;
        if (message->header_read < sizeof(Header))
            return 0;

        if (!valid_header(&message->header))
            return -1;

        uint32_t length = ntohl(message->header.length);
        if (length == 0)
            return 1;

        message->data = malloc((size_t)length + 1);
        if (message->data == NULL)
            return -1;
    }

    size_t length = ntohl(message->header.length);
    if (message->data_read < length) {
        ssize_t n = recv(fd, message->data + message->data_read, length - message->data_read, MSG_DONTWAIT);
        if (n == 0)
            return -1;
        if (n == -1) {
            if (errno == EAGAIN || errno == EINTR)
                return 0;
            return -1;
        }

        message->data_read += (size_t)n;
        if (message->data_read < length)
            return 0;
    }

    if (message->data != NULL)
        message->data[length] = '\0';
    return 1;
}

void clear_message(Message *message)
{
    free(message->data);
    memset(message, 0, sizeof(*message));
}

static int send_all(int fd, const void *data, size_t length)
{
    size_t sent = 0;

    while (sent < length) {
        ssize_t n = send(fd, (const char *)data + sent, length - sent, MSG_NOSIGNAL);

        if (n == -1 && errno == EINTR)
            continue;

        if (n <= 0)
            return -1;

        sent += (size_t)n;
    }

    return 0;
}

int send_message(int fd, const Header *header, const void *data)
{
    if (send_all(fd, header, sizeof(*header)) == -1)
        return -1;
    return send_all(fd, data, ntohl(header->length));
}
