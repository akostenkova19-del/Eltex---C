#include <arpa/inet.h>
#include <errno.h>
#include <linux/if_ether.h>
#include <net/if.h>
#include <netinet/ip.h>
#include <netinet/udp.h>
#include <netpacket/packet.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define CHAT_PORT 51000
#define DNS_PORT 53
#define CHAT_FILTER 1
#define DNS_FILTER 2
#define PACKET_SIZE (UINT16_MAX + ETH_HLEN)
#define OUTPUT_FILE "capture.txt"

static volatile sig_atomic_t stopped = 0;

static void handle_signal(int signal_number)
{
    (void)signal_number;
    stopped = 1;
}

static void print_mac(FILE *file, const unsigned char *mac)
{
    fprintf(file, "%02x:%02x:%02x:%02x:%02x:%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

static void process_packet(const unsigned char *packet, size_t length, int filter, double elapsed, FILE *file)
{
    struct ethhdr eth;
    struct iphdr ip;
    struct udphdr udp;

    if (length < sizeof(eth) + sizeof(ip))
        return;

    memcpy(&eth, packet, sizeof(eth));
    if (ntohs(eth.h_proto) != ETH_P_IP)
        return;

    memcpy(&ip, packet + sizeof(eth), sizeof(ip));
    if (ip.version != 4 || ip.protocol != IPPROTO_UDP)
        return;

    size_t ip_size = ip.ihl * 4;
    size_t ip_length = ntohs(ip.tot_len);

    if (ip_size < sizeof(ip) || ip_length < ip_size + sizeof(udp) || ip_length > length - sizeof(eth))
        return;

    memcpy(&udp, packet + sizeof(eth) + ip_size, sizeof(udp));
    size_t udp_length = ntohs(udp.len);
    if (udp_length < sizeof(udp) || udp_length > ip_length - ip_size)
        return;

    unsigned int source_port = ntohs(udp.source);
    unsigned int dest_port = ntohs(udp.dest);

    if (filter == CHAT_FILTER &&
        (source_port != CHAT_PORT || dest_port != CHAT_PORT))
        return;
    if (filter == DNS_FILTER && source_port != DNS_PORT && dest_port != DNS_PORT)
        return;

    char source_ip[INET_ADDRSTRLEN];
    char dest_ip[INET_ADDRSTRLEN];

    if (inet_ntop(AF_INET, &ip.saddr, source_ip, sizeof(source_ip)) == NULL ||
        inet_ntop(AF_INET, &ip.daddr, dest_ip, sizeof(dest_ip)) == NULL)
        return;

    fprintf(file, "%.6f  ", elapsed);
    print_mac(file, eth.h_source);
    fprintf(file, "  ");
    print_mac(file, eth.h_dest);
    fprintf(file, "  %s:%u -> %s:%u\n", source_ip, source_port, dest_ip, dest_port);
}

int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "Использование: %s <сетевой интерфейс>\n", argv[0]);
        return 1;
    }

    unsigned int index = if_nametoindex(argv[1]);
    if (index == 0) {
        perror("if_nametoindex");
        return 1;
    }

    int filter;
    printf("1. UDP-чат (порт %d)\n2. DNS (порт %d)\nВыберите фильтр: ", CHAT_PORT, DNS_PORT);
    fflush(stdout);
    if (scanf("%d", &filter) != 1 ||
        (filter != CHAT_FILTER && filter != DNS_FILTER)) {
        fprintf(stderr, "Неверный фильтр\n");
        return 1;
    }

    int sockfd = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
    if (sockfd == -1) {
        perror("socket");
        return 1;
    }

    struct sockaddr_ll local = {0};
    local.sll_family = AF_PACKET;
    local.sll_protocol = htons(ETH_P_ALL);
    local.sll_ifindex = (int)index;

    if (bind(sockfd, (struct sockaddr *)&local, sizeof(local)) == -1) {
        perror("bind");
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

    FILE *file = fopen(OUTPUT_FILE, "w+");
    if (file == NULL) {
        perror("fopen");
        close(sockfd);
        return 1;
    }
    fprintf(file, "Time (s)  Source MAC         Destination MAC    Source IP:port -> Destination IP:port\n");

    struct timespec start, now;
    if (clock_gettime(CLOCK_MONOTONIC, &start) == -1) {
        perror("clock_gettime");
        fclose(file);
        close(sockfd);
        return 1;
    }

    printf("Захват начался. Для завершения нажмите Ctrl+C.\n");
    fflush(stdout);

    unsigned char packet[PACKET_SIZE];
    struct pollfd fd = { .fd = sockfd, .events = POLLIN };
    int result = 0;

    while (!stopped) {
        int count = poll(&fd, 1, 1000);
        if (count == -1) {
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

        ssize_t length = recv(sockfd, packet, sizeof(packet), MSG_DONTWAIT);
        if (length == -1) {
            if (errno == EINTR)
                continue;
            perror("recv");
            result = 1;
            break;
        }

        if (clock_gettime(CLOCK_MONOTONIC, &now) == -1) {
            perror("clock_gettime");
            result = 1;
            break;
        }
        double elapsed = (now.tv_sec - start.tv_sec) + (now.tv_nsec - start.tv_nsec) / 1000000000.0;
        process_packet(packet, (size_t)length, filter, elapsed, file);
        if (ferror(file)) {
            fprintf(stderr, "Ошибка записи в файл\n");
            result = 1;
            break;
        }
    }

    close(sockfd);
    printf("\nЗахват завершён. Результаты:\n");
    if (fseek(file, 0, SEEK_SET) != 0) {
        perror("capture.txt");
        fclose(file);
        return 1;
    }
    char line[256];
    while (fgets(line, sizeof(line), file) != NULL)
        fputs(line, stdout);
    if (ferror(file)) {
        fprintf(stderr, "Ошибка чтения файла\n");
        result = 1;
    }
    if (fclose(file) == EOF) {
        perror("fclose");
        result = 1;
    }
    printf("Результаты сохранены в %s\n", OUTPUT_FILE);
    return result;
}
