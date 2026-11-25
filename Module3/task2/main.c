#include "ipc.h"
#include "roles.h"
#include "stop.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char *argv[])
{
    if (install_stop_handler() == -1) {
        perror("sigaction");
        return EXIT_FAILURE;
    }

    if (argc == 2 && strcmp(argv[1], "-b") == 0)
        return run_broker();

    if (argc >= 3) {
        for (int i = 2; i < argc; ++i) {
            if (!valid_topic(argv[i])) {
                fprintf(stderr, "Тема должна занимать от 1 до %d байт и не содержать запятых или переводов строки.\n", TOPIC_MAX);
                return EXIT_FAILURE;
            }
        }

        if (argc == 3 && strcmp(argv[1], "-p") == 0)
            return run_publisher(argv[2]);
        if (strcmp(argv[1], "-s") == 0)
            return run_subscriber(argc - 2, argv + 2);
    }

    fprintf(stderr, "Ошибка запуска\n");
    return EXIT_FAILURE;
}
