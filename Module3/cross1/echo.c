#include "echo.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/ip.h>
#include <netinet/udp.h>
#include <string.h>
#include <sys/socket.h>

volatile sig_atomic_t stopped = 0;

static void handle_signal(int sig)
{
    (void)sig;
    stopped = 1;
}

int setup_signals(void)
{
    struct sigaction action = {0};
    action.sa_handler = handle_signal;
    sigemptyset(&action.sa_mask);

    if (sigaction(SIGINT, &action, NULL) == -1 || sigaction(SIGTERM, &action, NULL) == -1)
        return -1;
    return 0;
}

int send_message(int sockfd, struct in_addr ip, uint16_t source_port, uint16_t dest_port, const char *text)
{
    unsigned char packet[sizeof(struct udphdr) + MAX_REPLY];
    size_t length = strlen(text);
    if (length > MAX_REPLY) {
        errno = EMSGSIZE;
        return -1;
    }

    struct udphdr udp = {0};
    udp.source = htons(source_port);
    udp.dest = htons(dest_port);
    udp.len = htons(sizeof(udp) + length);
    udp.check = 0;

    memcpy(packet, &udp, sizeof(udp));
    memcpy(packet + sizeof(udp), text, length);

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr = ip;

    ssize_t sent;
    do {
        sent = sendto(sockfd, packet, sizeof(udp) + length, 0, (struct sockaddr *)&addr, sizeof(addr));
    } while (sent == -1 && errno == EINTR);

    return sent == -1 ? -1 : 0;
}

int receive_message(int sockfd, struct in_addr *ip, uint16_t *source_port, uint16_t *dest_port, char text[MAX_REPLY + 1])
{
    unsigned char packet[UINT16_MAX];
    struct iphdr ip_header;
    struct udphdr udp;

    ssize_t n = recv(sockfd, packet, sizeof(packet), MSG_DONTWAIT);
    if (n == -1) {
        if (errno == EINTR || errno == EAGAIN)
            return 0;
        return -1;
    }
    if ((size_t)n < sizeof(ip_header))
        return 0;

    memcpy(&ip_header, packet, sizeof(ip_header));
    size_t ip_size = ip_header.ihl * 4;
    size_t ip_length = ntohs(ip_header.tot_len);

    if (ip_size < sizeof(ip_header) || ip_length < ip_size + sizeof(udp) || ip_length > (size_t)n)
        return 0;

    memcpy(&udp, packet + ip_size, sizeof(udp));
    size_t udp_length = ntohs(udp.len);
    if (udp_length < sizeof(udp) || udp_length > ip_length - ip_size)
        return 0;

    size_t length = udp_length - sizeof(udp);

    ip->s_addr = ip_header.saddr;
    *source_port = ntohs(udp.source);
    *dest_port = ntohs(udp.dest);
    memcpy(text, packet + ip_size + sizeof(udp), length);
    text[length] = '\0';
    return 1;
}
