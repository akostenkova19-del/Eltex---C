#include "ipc.h"
#include "roles.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/ipc.h>
#include <sys/sem.h>
#include <sys/shm.h>

union semun {
    int val;
    struct semid_ds *buf;
    unsigned short *array;
};

int run_producer(void)
{
    key_t memory_key = ftok(".", 'M');
    key_t semaphore_key = ftok(".", 'S');
    int semid, shmid;
    int last = 0;
    int free_index = FIRST_BLOCK;
    int total = 0;
    int result = 0;
    SharedMemory *memory;
    union semun arg;

    if (memory_key == (key_t)-1 || semaphore_key == (key_t)-1) {
        perror("ftok");
        return 1;
    }

    semid = semget(semaphore_key, 1, IPC_CREAT | IPC_EXCL | 0600);
    if (semid == -1) {
        perror("semget");
        return 1;
    }

    shmid = shmget(memory_key, sizeof(SharedMemory), IPC_CREAT | IPC_EXCL | 0600);
    if (shmid == -1) {
        perror("shmget");
        semctl(semid, 0, IPC_RMID);
        return 1;
    }

    memory = shmat(shmid, NULL, 0);
    if (memory == (void *)-1) {
        perror("shmat");
        shmctl(shmid, IPC_RMID, NULL);
        semctl(semid, 0, IPC_RMID);
        return 1;
    }

    arg.val = 1;
    if (semctl(semid, 0, SETVAL, arg) == -1) {
        perror("semctl SETVAL");
        result = 1;
        goto cleanup;
    }

    srand((unsigned)time(NULL));
    printf("Производитель PID=%ld начал работу.\n", (long)getpid());
    fflush(stdout);

    while (1) {
        int position, count, i;
        int free_cells;

        if (lock_memory(semid) == -1) {
            perror("semop lock");
            result = 1;
            goto cleanup;
        }

        free_cells = MEMORY_SIZE - free_index;
        if (free_cells < BLOCK_HEADER + 1) {
            memory->finished = 1;
            printf("Производитель: память заполнена, создано массивов: %d.\n", total);
            fflush(stdout);
            if (unlock_memory(semid) == -1) {
                perror("semop unlock");
                result = 1;
            }
            break;
        }

        count = 1 + rand() % MAX_NUMBERS;
        if (count > free_cells - BLOCK_HEADER)
            count = free_cells - BLOCK_HEADER;

        position = free_index;
        memory->data[position] = count;
        memory->data[position + 1] = 0;
        for (i = 0; i < count; i++)
            memory->data[position + BLOCK_HEADER + i] = rand() % 201 - 100;

        if (last != 0)
            memory->data[last + 1] = position;
        last = position;
        free_index += BLOCK_HEADER + count;
        total++;

        printf("Производитель: массив %d, элементов %d, числа:", total, count);
        for (i = 0; i < count; i++)
            printf(" %d", memory->data[position + BLOCK_HEADER + i]);
        printf("\n");
        fflush(stdout);

        if (unlock_memory(semid) == -1) {
            perror("semop unlock");
            result = 1;
            break;
        }
        sleep(PAUSE_SECONDS);
    }

    while (result == 0) {
        int position;

        if (lock_memory(semid) == -1) {
            perror("semop lock");
            result = 1;
            break;
        }

        for (position = FIRST_BLOCK; position != 0; position = memory->data[position + 1]) {
            if (memory->data[position] != 0)
                break;
        }

        if (unlock_memory(semid) == -1) {
            perror("semop unlock");
            result = 1;
            break;
        }
        if (position == 0)
            break;
        sleep(PAUSE_SECONDS);
    }

    if (result == 0) {
        struct shmid_ds info;
        while (1) {
            if (shmctl(shmid, IPC_STAT, &info) == -1) {
                perror("shmctl IPC_STAT");
                result = 1;
                break;
            }
            if (info.shm_nattch == 1)
                break;
            sleep(PAUSE_SECONDS);
        }
        if (result == 0)
            printf("Производитель: все массивы обработаны.\n");
    }

cleanup:
    if (shmdt(memory) == -1) {
        perror("shmdt");
        result = 1;
    }
    if (shmctl(shmid, IPC_RMID, NULL) == -1) {
        perror("shmctl IPC_RMID");
        result = 1;
    }
    if (semctl(semid, 0, IPC_RMID) == -1) {
        perror("semctl IPC_RMID");
        result = 1;
    }
    return result;
}
