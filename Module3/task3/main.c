#include "chat.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "Запуск: %s имя_очереди\n", argv[0]);
        return EXIT_FAILURE;
    }

    if (run_chat(argv[1]) == -1) {
        perror("Чат");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
