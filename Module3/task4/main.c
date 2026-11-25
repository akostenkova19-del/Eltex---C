#include "roles.h"

#include <stdio.h>
#include <string.h>

int main(int argc, char *argv[])
{
    if (argc == 2 && strcmp(argv[1], "producer") == 0)
        return run_producer();

    if (argc == 2 && strcmp(argv[1], "consumer") == 0)
        return run_consumer();

    fprintf(stderr, "Использование: %s producer|consumer\n", argv[0]);
    return 1;
}
