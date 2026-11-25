#ifndef CHAT_H
#define CHAT_H

#define CHAT_PORT 51000
#define MAX_NAME 32
#define MAX_TEXT 512
#define PACKET_SIZE 1024

int run_chat(const char *name);

#endif
