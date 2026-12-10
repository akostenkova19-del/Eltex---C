#ifndef ECHO_H
#define ECHO_H

#include <netinet/in.h>
#include <signal.h>
#include <stdint.h>

#define SERVER_PORT 52000
#define MAX_TEXT 1024
#define MAX_REPLY (MAX_TEXT + 32)
#define CLOSE_MESSAGE "/exit"

extern volatile sig_atomic_t stopped;

int setup_signals(void);
int send_message(int sockfd, struct in_addr ip, uint16_t source_port, uint16_t dest_port, const char *text);
int receive_message(int sockfd, struct in_addr *ip, uint16_t *source_port, uint16_t *dest_port, char text[MAX_REPLY + 1]);

#endif
