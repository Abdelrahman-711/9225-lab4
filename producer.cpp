#define _POSIX_C_SOURCE 200809L

#include <iostream>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <random>
#include <chrono>
#include <thread>
#include <ctime>
#include <cerrno>
#include <csignal>

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <semaphore.h>

using namespace std;

// has to match consumer.cpp
const char *SHM_NAME = "/lab4_prices";
const char *MUTEX_NAME = "/lab4_mutex";
const char *EMPTY_NAME = "/lab4_empty";
const char *FULL_NAME = "/lab4_full";

struct SharedData {
    int in;
    int out;
    int size;
    int reserved;   // padding for alignment
    int producer_count;
};

struct PriceItem {
    char name[11];
    double price;
};

volatile sig_atomic_t keepRunning = 1;

void stop_program(int) {
    keepRunning = 0;
}

void print_time() {
    timespec now;
    clock_gettime(CLOCK_REALTIME, &now);

    tm local_time;
    localtime_r(&now.tv_sec, &local_time);

    char time_text[30];
    strftime(time_text, sizeof(time_text), "%Y/%m/%d %H:%M:%S", &local_time);

    fprintf(stderr, "[%s.%03ld]", time_text, now.tv_nsec / 1000000);
}

bool valid_commodity(const string &name) {
    const char *names[] = {
        "ALUMINIUM", "COPPER", "COTTON", "CRUDEOIL", "GOLD",
        "LEAD", "MENTHAOIL", "NATURALGAS", "NICKEL", "SILVER", "ZINC"
    };

    for (int i = 0; i < 11; i++) {
        if (name == names[i]) {
            return true;
        }
    }
    return false;
}

int main(int argc, char *argv[]) {
    if (argc != 6) {
        cerr << "Usage: ./producer NAME MEAN STDDEV INTERVAL_MS BUFFER_SIZE\n";
        return 1;
    }

    string commodity = argv[1];
    double mean = atof(argv[2]);
    double stddev = atof(argv[3]);
    int interval = atoi(argv[4]);
    int n = atoi(argv[5]);

    if (!valid_commodity(commodity) || commodity.length() > 10) {
        cerr << "Unknown commodity. Use one of the 11 names in the lab.\n";
        return 1;
    }

    if (stddev <= 0 || interval <= 0 || n <= 0) {
        cerr << "STDDEV must be >= 0, and INTERVAL_MS and BUFFER_SIZE must be > 0.\n";
        return 1;
    }

    int fd = shm_open(SHM_NAME, O_RDWR, 0666);
    if (fd == -1) {
        perror("shm_open");
        cerr << "Start the consumer first, and use the same buffer size.\n";
        return 1;
    }

    size_t memory_size = sizeof(SharedData) + n * sizeof(PriceItem);

    void *memory = mmap(NULL, memory_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (memory == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return 1;
    }

    SharedData *shared = (SharedData *)memory;
    PriceItem *buffer = (PriceItem *)((char *)memory + sizeof(SharedData));

    if (shared->size != n) {
        cerr << "Buffer size does not match the consumer.\n";
        munmap(memory, memory_size);
        close(fd);
        return 1;
    }

    sem_t *mutex = sem_open(MUTEX_NAME, 0);
    sem_t *empty = sem_open(EMPTY_NAME, 0);
    sem_t *full = sem_open(FULL_NAME, 0);

    if (mutex == SEM_FAILED || empty == SEM_FAILED || full == SEM_FAILED) {
        perror("sem_open");
        if (mutex != SEM_FAILED) sem_close(mutex);
        if (empty != SEM_FAILED) sem_close(empty);
        if (full != SEM_FAILED) sem_close(full);
        munmap(memory, memory_size);
        close(fd);
        return 1;
    }

    if (sem_wait(mutex) == -1) {
        perror("sem_wait mutex");
        sem_close(mutex);
        sem_close(empty);
        sem_close(full);
        munmap(memory, memory_size);
        close(fd);
        return 1;
    }

    if (shared->producer_count >= 20) {
        sem_post(mutex);

        cerr << "Maximum number of producers reached (20).\n";

        sem_close(mutex);
        sem_close(empty);
        sem_close(full);
        munmap(memory, memory_size);
        close(fd);
        return 1;
    }

    shared->producer_count++;

    sem_post(mutex);

    // let ctrl+c break out of sem_wait cleanly
    struct sigaction action;
    action.sa_handler = stop_program;
    sigemptyset(&action.sa_mask);
    action.sa_flags = 0;
    sigaction(SIGINT, &action, NULL);
    sigaction(SIGTERM, &action, NULL);

    random_device rd;
    mt19937 generator(rd());
    normal_distribution<double> distribution(mean, stddev);

    while (keepRunning) {
        double price = distribution(generator);

        print_time();
        fprintf(stderr, " %s: generating a new value %.2lf\n", commodity.c_str(), price);

        if (sem_wait(empty) == -1) {
            if (errno == EINTR) continue;
            perror("sem_wait empty");
            break;
        }

        print_time();
        fprintf(stderr, " %s: trying to get mutex on shared buffer\n", commodity.c_str());

        if (sem_wait(mutex) == -1) {
            sem_post(empty);
            if (errno == EINTR) continue;
            perror("sem_wait mutex");
            break;
        }

        strcpy(buffer[shared->in].name, commodity.c_str());
        buffer[shared->in].price = price;
        shared->in = (shared->in + 1) % shared->size;

        print_time();
        fprintf(stderr, " %s: placing %.2lf on shared buffer\n", commodity.c_str(), price);

        sem_post(mutex);
        sem_post(full);

        print_time();
        fprintf(stderr, " %s: sleeping for %d ms\n", commodity.c_str(), interval);

        this_thread::sleep_for(chrono::milliseconds(interval));
    }

    if (sem_wait(mutex) == 0) {
        shared->producer_count--;
        sem_post(mutex);
    }

    sem_close(mutex);
    sem_close(empty);
    sem_close(full);
    munmap(memory, memory_size);
    close(fd);

    return 0;
}