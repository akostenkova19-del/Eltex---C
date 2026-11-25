#include "ipc.h"
#include "roles.h"

#include <fcntl.h>
#include <stdio.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

int run_consumer(void)
{
    sem_t *sem = sem_open(SEM_NAME, 0);
    if (sem == SEM_FAILED) {
        perror("sem_open");
        return 1;
    }

    int fd = shm_open(SHM_NAME, O_RDWR, 0);
    if (fd == -1) {
        perror("shm_open");
        sem_close(sem);
        return 1;
    }

    SharedMemory *memory = mmap(NULL, sizeof(SharedMemory), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);

    if (memory == MAP_FAILED) {
        perror("mmap");
        sem_close(sem);
        return 1;
    }

    int result = 0;
    printf("Потребитель PID=%ld начал работу.\n", (long)getpid());

    while (1) {
        int found = 0;
        int finished;
        int number = 1;

        if (sem_wait(sem) == -1) {
            perror("sem_wait");
            result = 1;
            break;
        }

        for (int position = FIRST_BLOCK; position != 0;
             position = memory->data[position + 1], number++) {
            int count = memory->data[position];
            if (count == 0)
                continue;

            int minimum = memory->data[position + BLOCK_HEADER];
            int maximum = minimum;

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

        if (sem_post(sem) == -1) {
            perror("sem_post");
            result = 1;
            break;
        }

        if (finished && !found)
            break;

        sleep(PAUSE_SECONDS);
    }

    if (munmap(memory, sizeof(*memory)) == -1) {
        perror("munmap");
        result = 1;
    }
    if (sem_close(sem) == -1) {
        perror("sem_close");
        result = 1;
    }

    if (result == 0)
        printf("Потребитель PID=%ld завершил работу.\n", (long)getpid());

    return result;
}
