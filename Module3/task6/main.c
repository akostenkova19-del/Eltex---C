#include "chat.h"

#include <stdio.h>
#include <string.h>

int main(int argc, char *argv[])
{
    if (argc != 2 || argv[1][0] == '\0' ||
        strlen(argv[1]) >= MAX_NAME || strchr(argv[1], '|') != NULL) {
        fprintf(stderr, "Использование: %s <имя>\n", argv[0]);
        return 1;
    }

    return run_chat(argv[1]);
}
