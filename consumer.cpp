#define _POSIX_C_SOURCE 200809L

#include <iostream>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <cerrno>
#include <csignal>

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <semaphore.h>

using namespace std;

// has to match producer.cpp
const char *SHM_NAME = "/lab4_prices";
const char *MUTEX_NAME = "/lab4_mutex";
const char *EMPTY_NAME = "/lab4_empty";
const char *FULL_NAME = "/lab4_full";

struct SharedData {
    int in;
    int out;
    int size;
    int reserved;
    int producer_count;
};

struct PriceItem {
    char name[11];
    double price;
};

struct CommodityInfo {
    string name;
    double currentPrice;
    double previousPrice;
    double averagePrice;
    double previousAverage;
    double readings[5];
    int readingCount;
    int nextReading;
};

volatile sig_atomic_t keepRunning = 1;

void stop_program(int) {
    keepRunning = 0;
}

int find_commodity(CommodityInfo commodities[], const string &name) {
    for (int i = 0; i < 11; i++) {
        if (commodities[i].name == name) {
            return i;
        }
    }
    return -1;
}

const char *get_arrow(double current, double previous, bool has_previous) {
    if (!has_previous) return "-";
    if (current > previous) return "↑";
    if (current < previous) return "↓";
    return "-";
}

void show_dashboard(CommodityInfo commodities[]) {
    // clear screen
    printf("\033[1;1H\033[2J");

    printf("+--------------+------------------+------------------+\n");
    printf("| Commodity    | Price            | AvgPrice         |\n");
    printf("+--------------+------------------+------------------+\n");

    for (int i = 0; i < 11; i++) {
        bool has_previous = (commodities[i].readingCount > 1);

        const char *price_arrow = get_arrow(
            commodities[i].currentPrice,
            commodities[i].previousPrice,
            has_previous
        );

        const char *average_arrow = get_arrow(
            commodities[i].averagePrice,
            commodities[i].previousAverage,
            has_previous
        );

        printf("| %-12s | %7.2lf %-2s       | %7.2lf %-2s       |\n",
               commodities[i].name.c_str(),
               commodities[i].currentPrice,
               price_arrow,
               commodities[i].averagePrice,
               average_arrow);
    }

    printf("+--------------+------------------+------------------+\n");
    fflush(stdout);
}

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

    // clear out anything left over from an old run
    shm_unlink(SHM_NAME);
    sem_unlink(MUTEX_NAME);
    sem_unlink(EMPTY_NAME);
    sem_unlink(FULL_NAME);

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
    PriceItem *buffer = (PriceItem *)((char *)memory + sizeof(SharedData));

    shared->in = 0;
    shared->out = 0;
    shared->size = n;
    shared->reserved = 0;
    shared->producer_count = 0;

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

    CommodityInfo commodities[11];
    const char *names[11] = {
        "ALUMINIUM", "COPPER", "COTTON", "CRUDEOIL", "GOLD",
        "LEAD", "MENTHAOIL", "NATURALGAS", "NICKEL", "SILVER", "ZINC"
    };

    for (int i = 0; i < 11; i++) {
        commodities[i].name = names[i];
        commodities[i].currentPrice = 0.0;
        commodities[i].previousPrice = 0.0;
        commodities[i].averagePrice = 0.0;
        commodities[i].previousAverage = 0.0;
        commodities[i].readingCount = 0;
        commodities[i].nextReading = 0;

        for (int j = 0; j < 5; j++) {
            commodities[i].readings[j] = 0.0;
        }
    }

    // let ctrl+c break out of sem_wait cleanly
    struct sigaction action;
    action.sa_handler = stop_program;
    sigemptyset(&action.sa_mask);
    action.sa_flags = 0;
    sigaction(SIGINT, &action, NULL);
    sigaction(SIGTERM, &action, NULL);

    show_dashboard(commodities);

    while (keepRunning) {
        if (sem_wait(full) == -1) {
            if (errno == EINTR) continue;
            perror("sem_wait full");
            break;
        }

        if (sem_wait(mutex) == -1) {
            sem_post(full);
            if (errno == EINTR) continue;
            perror("sem_wait mutex");
            break;
        }

        PriceItem item = buffer[shared->out];
        shared->out = (shared->out + 1) % shared->size;

        sem_post(mutex);
        sem_post(empty);

        int index = find_commodity(commodities, item.name);
        if (index != -1) {
            CommodityInfo &c = commodities[index];

            c.previousPrice = c.currentPrice;
            c.previousAverage = c.averagePrice;

            // keep the last 5 readings around for the rolling average
            c.currentPrice = item.price;
            c.readings[c.nextReading] = item.price;
            c.nextReading = (c.nextReading + 1) % 5;

            if (c.readingCount < 5) {
                c.readingCount++;
            }

            double total = 0.0;
            for (int i = 0; i < c.readingCount; i++) {
                total += c.readings[i];
            }
            c.averagePrice = total / c.readingCount;

            show_dashboard(commodities);
        }
    }

    // cleanup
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