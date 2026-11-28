#ifndef CHAT_H
#define CHAT_H

#include <stddef.h>
#include <stdint.h>

#define CHAT_PORT 51000
#define MAX_CLIENTS 16
#define MAX_NAME 32
#define MAX_TEXT 512
#define MAX_FILENAME 128
#define MAX_FILE_SIZE (16 * 1024 * 1024)
#define MAX_PENDING (2 * (MAX_FILE_SIZE + sizeof(Header)))

#define JOIN 1
#define MSG 2
#define LEAVE 3
#define FILE_MSG 4

typedef struct {
    uint32_t type;
    uint32_t length;
    char name[MAX_NAME];
    char filename[MAX_FILENAME];
} Header;

typedef struct {
    Header header;
    size_t header_read;
    char *data;
    size_t data_read;
} Message;

void make_header(Header *header, uint32_t type, uint32_t length, const char *name, const char *filename);
int receive_message(int fd, Message *message);
void clear_message(Message *message);
int send_message(int fd, const Header *header, const void *data);
int valid_filename(const char *name);

#endif
