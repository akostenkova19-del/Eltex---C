#include "ipc.h"
#include <sys/sem.h>

int lock_memory(int semid)
{
    struct sembuf lock = {0, -1, 0};
    return semop(semid, &lock, 1);
}

int unlock_memory(int semid)
{
    struct sembuf unlock[2] = {{0, 0, 0}, {0, 1, 0}};
    return semop(semid, unlock, 2);
}
