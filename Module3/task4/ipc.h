#ifndef IPC_H
#define IPC_H

#define MEMORY_SIZE 96
#define MAX_NUMBERS 10
#define PAUSE_SECONDS 1
#define FIRST_BLOCK 1
#define BLOCK_HEADER 2

typedef struct {
    int finished;
    int data[MEMORY_SIZE];
} SharedMemory;

int lock_memory(int semid);
int unlock_memory(int semid);

#endif
