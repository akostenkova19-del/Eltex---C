#include "ipc.h"
#include "roles.h"

#include <fcntl.h>
#include <stdio.h>
#include <semaphore.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

int run_producer(void)
{
    int fd = shm_open(SHM_NAME, O_CREAT | O_EXCL | O_RDWR, 0600);
    if (fd == -1) {
        perror("shm_open");
        return 1;
    }

    if (ftruncate(fd, sizeof(SharedMemory)) == -1) {
        perror("ftruncate");
        close(fd);
        shm_unlink(SHM_NAME);
        return 1;
    }

    SharedMemory *memory = mmap(NULL, sizeof(SharedMemory), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);

    if (memory == MAP_FAILED) {
        perror("mmap");
        shm_unlink(SHM_NAME);
        return 1;
    }

    memory->finished = 0;

    sem_t *sem = sem_open(SEM_NAME, O_CREAT | O_EXCL, 0600, 1);
    if (sem == SEM_FAILED) {
        perror("sem_open");
        munmap(memory, sizeof(*memory));
        shm_unlink(SHM_NAME);
        return 1;
    }

    int last = 0;
    int free_index = FIRST_BLOCK;
    int total = 0;
    int result = 0;

    srand((unsigned)time(NULL));
    printf("Производитель PID=%ld начал работу.\n", (long)getpid());

    while (1) {
        if (sem_wait(sem) == -1) {
            perror("sem_wait");
            result = 1;
            goto cleanup;
        }

        int free_cells = MEMORY_SIZE - free_index;
        if (free_cells < BLOCK_HEADER + 1) {
            memory->finished = 1;
            printf("Производитель: память заполнена, создано массивов: %d.\n", total);
            if (sem_post(sem) == -1) {
                perror("sem_post");
                result = 1;
                goto cleanup;
            }
            break;
        }

        int count = 1 + rand() % MAX_NUMBERS;
        if (count > free_cells - BLOCK_HEADER)
            count = free_cells - BLOCK_HEADER;

        int position = free_index;
        memory->data[position] = count;
        memory->data[position + 1] = 0;

        for (int i = 0; i < count; i++)
            memory->data[position + BLOCK_HEADER + i] = rand() % 201 - 100;

        if (last != 0)
            memory->data[last + 1] = position;

        last = position;
        free_index += BLOCK_HEADER + count;
        total++;

        printf("Производитель: массив %d, элементов %d, числа:", total, count);
        for (int i = 0; i < count; i++)
            printf(" %d", memory->data[position + BLOCK_HEADER + i]);
        printf("\n");
        fflush(stdout);

        if (sem_post(sem) == -1) {
            perror("sem_post");
            result = 1;
            goto cleanup;
        }

        sleep(PAUSE_SECONDS);
    }

    while (result == 0) {
        if (sem_wait(sem) == -1) {
            perror("sem_wait");
            result = 1;
            goto cleanup;
        }

        int position;
        for (position = FIRST_BLOCK; position != 0;
             position = memory->data[position + 1]) {
            if (memory->data[position] != 0)
                break;
        }

        if (sem_post(sem) == -1) {
            perror("sem_post");
            result = 1;
            goto cleanup;
        }

        if (position == 0)
            break;

        sleep(PAUSE_SECONDS);
    }

    if (result == 0)
        printf("Производитель: все массивы обработаны.\n");

cleanup:
    if (sem_unlink(SEM_NAME) == -1) {
        perror("sem_unlink");
        result = 1;
    }

    if (shm_unlink(SHM_NAME) == -1) {
        perror("shm_unlink");
        result = 1;
    }

    if (sem_close(sem) == -1) {
        perror("sem_close");
        result = 1;
    }

    if (munmap(memory, sizeof(*memory)) == -1) {
        perror("munmap");
        result = 1;
    }

    return result;
}
