Here’s a simple GitHub-ready `README.md`:

```md
# Lab 4 - Producer Consumer

A simple C++ implementation of the **Producer-Consumer problem** using POSIX Interprocess Communication (IPC).

## Overview

The project uses:

- **Shared Memory** to share data between processes.
- **Semaphores** to control access to the shared buffer.
- **Circular Buffer** to store prices.
- **Normal Distribution** to generate random prices.
- `clock_gettime()` to display timestamps.

## Files

```text
├── producer.cpp
├── consumer.cpp
├── Makefile
└── README.md
```

### `producer.cpp`
Generates random prices for a commodity and puts them into the shared buffer.

### `consumer.cpp`
Reads prices from the shared buffer, calculates the average of the latest 5 readings, and displays the dashboard.

### `Makefile`
Compiles the Producer and Consumer programs.

## How to Run

### 1. Compile

```bash
make
```

### 2. Start the Consumer

```bash
./consumer 4
```

The `4` is the buffer size.

### 3. Start a Producer

In another terminal:

```bash
./producer GOLD 1800 5 1000 4
```

Arguments:

```text
commodity  mean  stddev  interval(ms)  buffer_size
```

Example:

```bash
./producer SILVER 30 1.5 1500 4
```

Multiple producers can run at the same time.

## Example

```text
GOLD       1801.25 ↑    1800.84 ↑
SILVER       29.82 ↓      30.15 ↑
COPPER      101.43 ↑     100.92 ↓
```

## Technologies

- C++
- POSIX Shared Memory
- POSIX Semaphores
- Linux
- Makefile
```