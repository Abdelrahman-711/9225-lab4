#define _POSIX_C_SOURCE 200809L

#include <iostream>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <semaphore.h>

using namespace std;

const char *SHM_NAME = "/lab4_prices";
const char *MUTEX_NAME = "/lab4_mutex";
const char *EMPTY_NAME = "/lab4_empty";
const char *FULL_NAME = "/lab4_full";

struct SharedData {
    int in;
    int out;
    int size;
    int reserved;
};

struct PriceItem {
    char name[11];
    double price;
};

int main(int argc, char *argv[]) {
    if (argc != 2) {
        cerr << "Usage: ./consumer BUFFER_SIZE\n";
        return 1;
    }

    int n = atoi(argv[1]);
    if (n <= 0) {
        cerr << "BUFFER_SIZE must be greater than zero.\n";
        return 1;
    }

    size_t memory_size = sizeof(SharedData) + n * sizeof(PriceItem);

    int fd = shm_open(SHM_NAME, O_CREAT | O_EXCL | O_RDWR, 0666);
    if (fd == -1) {
        perror("shm_open");
        return 1;
    }

    if (ftruncate(fd, memory_size) == -1) {
        perror("ftruncate");
        close(fd);
        shm_unlink(SHM_NAME);
        return 1;
    }

    void *memory = mmap(NULL, memory_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (memory == MAP_FAILED) {
        perror("mmap");
        close(fd);
        shm_unlink(SHM_NAME);
        return 1;
    }

    SharedData *shared = (SharedData *)memory;
    shared->in = 0;
    shared->out = 0;
    shared->size = n;
    shared->reserved = 0;

    sem_t *mutex = sem_open(MUTEX_NAME, O_CREAT | O_EXCL, 0666, 1);
    sem_t *empty = sem_open(EMPTY_NAME, O_CREAT | O_EXCL, 0666, n);
    sem_t *full = sem_open(FULL_NAME, O_CREAT | O_EXCL, 0666, 0);

    if (mutex == SEM_FAILED || empty == SEM_FAILED || full == SEM_FAILED) {
        perror("sem_open");
        if (mutex != SEM_FAILED) sem_close(mutex);
        if (empty != SEM_FAILED) sem_close(empty);
        if (full != SEM_FAILED) sem_close(full);
        munmap(memory, memory_size);
        close(fd);
        shm_unlink(SHM_NAME);
        sem_unlink(MUTEX_NAME);
        sem_unlink(EMPTY_NAME);
        sem_unlink(FULL_NAME);
        return 1;
    }

    cout << "Shared memory and semaphores created successfully.\n";

    sem_close(mutex);
    sem_close(empty);
    sem_close(full);
    munmap(memory, memory_size);
    close(fd);

    sem_unlink(MUTEX_NAME);
    sem_unlink(EMPTY_NAME);
    sem_unlink(FULL_NAME);
    shm_unlink(SHM_NAME);

    return 0;
}