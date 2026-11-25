#include "ipc.h"
#include "roles.h"

#include <stdio.h>
#include <unistd.h>
#include <sys/ipc.h>
#include <sys/sem.h>
#include <sys/shm.h>

int run_consumer(void)
{
    key_t memory_key = ftok(".", 'M');
    key_t semaphore_key = ftok(".", 'S');
    int shmid, semid;
    int result = 0;
    SharedMemory *memory;

    if (memory_key == (key_t)-1 || semaphore_key == (key_t)-1) {
        perror("ftok");
        return 1;
    }

    shmid = shmget(memory_key, sizeof(SharedMemory), 0600);
    if (shmid == -1) {
        perror("shmget");
        return 1;
    }

    semid = semget(semaphore_key, 1, 0600);
    if (semid == -1) {
        perror("semget");
        return 1;
    }

    memory = shmat(shmid, NULL, 0);
    if (memory == (void *)-1) {
        perror("shmat");
        return 1;
    }

    printf("Потребитель PID=%ld начал работу.\n", (long)getpid());
    fflush(stdout);

    while (1) {
        int position, number = 1;
        int found = 0;
        int finished;

        if (lock_memory(semid) == -1) {
            perror("semop lock");
            result = 1;
            break;
        }

        for (position = FIRST_BLOCK; position != 0; position = memory->data[position + 1], number++) {
            int count = memory->data[position];
            int minimum, maximum;

            if (count == 0)
                continue;

            minimum = memory->data[position + BLOCK_HEADER];
            maximum = minimum;
            for (int i = 1; i < count; i++) {
                int value = memory->data[position + BLOCK_HEADER + i];
                if (value < minimum)
                    minimum = value;
                if (value > maximum)
                    maximum = value;
            }

            printf("Потребитель PID=%ld: массив %d, min=%d, max=%d\n", (long)getpid(), number, minimum, maximum);
            fflush(stdout);
            memory->data[position] = 0;
            found = 1;
            break;
        }

        finished = memory->finished;
        if (unlock_memory(semid) == -1) {
            perror("semop unlock");
            result = 1;
            break;
        }

        if (finished && !found)
            break;
        sleep(PAUSE_SECONDS);
    }

    if (shmdt(memory) == -1) {
        perror("shmdt");
        result = 1;
    }
    if (result == 0)
        printf("Потребитель PID=%ld завершил работу.\n", (long)getpid());
    return result;
}
