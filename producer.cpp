#define _POSIX_C_SOURCE 200809L

#include <iostream>
#include <cstdlib>
#include <string>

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

    cout << "Producer ready: " << commodity << " mean=" << mean << "\n";
    return 0;
}