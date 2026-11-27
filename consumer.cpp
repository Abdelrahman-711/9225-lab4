#define _POSIX_C_SOURCE 200809L

#include <iostream>
#include <cstdlib>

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

    cout << "Consumer initialized with buffer size: " << n << "\n";
    return 0;
}