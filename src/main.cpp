#include <atomic>
#include <chrono>
#include <csignal>
#include <iostream>
#include <limits>
#include <mutex>
#include <random>
#include <semaphore>
#include <string>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

std::mutex mutexSem;
std::binary_semaphore wrt(1);

std::atomic<bool> running{true};

int readCount = 0;
int sharedValue = 0;
bool firstWriteDone = false;
int readsSinceLastWrite = 0;

int readersCount = 0;
int writersCount = 0;

std::vector<std::string> readerState;
std::vector<std::string> writerState;

void clearScreen() {
    std::cout << "\033[2J\033[H";
}

void render() {
    std::lock_guard<std::mutex> lock(mutexSem);

    clearScreen();
    std::cout << "Reads since last write: " << readsSinceLastWrite << "\n\n";

    for (int i = 0; i < readersCount; ++i) {
        std::cout << "reader" << i + 1 << " - " << readerState[i] << '\n';
    }

    for (int i = 0; i < writersCount; ++i) {
        std::cout << "writer" << i + 1 << " - " << writerState[i] << '\n';
    }

    std::cout.flush();
}

void handleSigint(int) {
    running = false;
}

int readPositive(const std::string& prompt) {
    int value;

    while (true) {
        std::cout << prompt;
        if (std::cin >> value && value > 0) {
            return value;
        }

        std::cin.clear();
        std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        std::cout << "Enter a positive integer.\n";
    }
}

void reader(int id) {
    std::mt19937 gen(std::random_device{}());
    std::uniform_int_distribution<int> waitDist(300, 900);
    std::uniform_int_distribution<int> readDist(500, 1200);

    while (running) {
        {
            std::lock_guard<std::mutex> lock(mutexSem);
            readerState[id] = "waiting";
        }
        render();

        std::this_thread::sleep_for(std::chrono::milliseconds(waitDist(gen)));

        while (running) {
            {
                std::lock_guard<std::mutex> lock(mutexSem);
                if (firstWriteDone) {
                    break;
                }
            }
            std::this_thread::sleep_for(50ms);
        }

        if (!running) {
            break;
        }

        int value = 0;
        bool firstReader = false;

        {
            std::unique_lock<std::mutex> lock(mutexSem);
            readCount++;
            if (readCount == 1) {
                firstReader = true;
                lock.unlock();
                wrt.acquire();
                lock.lock();
            }

            value = sharedValue;
            readsSinceLastWrite++;
            readerState[id] = std::to_string(value);
        }

        render();
        std::this_thread::sleep_for(std::chrono::milliseconds(readDist(gen)));

        bool lastReader = false;

        {
            std::lock_guard<std::mutex> lock(mutexSem);
            readCount--;
            if (readCount == 0) {
                lastReader = true;
            }
        }

        if (lastReader) {
            wrt.release();
        }
    }

    {
        std::lock_guard<std::mutex> lock(mutexSem);
        readerState[id] = "finished";
    }
    render();
}

void writer(int id) {
    std::mt19937 gen(std::random_device{}());
    std::uniform_int_distribution<int> waitDist(700, 1500);
    std::uniform_int_distribution<int> writeDist(700, 1300);
    std::uniform_int_distribution<int> valueDist(1, 99);

    while (running) {
        {
            std::lock_guard<std::mutex> lock(mutexSem);
            writerState[id] = "waiting";
        }
        render();

        std::this_thread::sleep_for(std::chrono::milliseconds(waitDist(gen)));

        while (running) {
            {
                std::lock_guard<std::mutex> lock(mutexSem);
                if (!firstWriteDone || readsSinceLastWrite >= 3) {
                    break;
                }
            }
            std::this_thread::sleep_for(50ms);
        }

        if (!running) {
            break;
        }

        wrt.acquire();

        int newValue = valueDist(gen);

        {
            std::lock_guard<std::mutex> lock(mutexSem);
            sharedValue = newValue;
            firstWriteDone = true;
            readsSinceLastWrite = 0;
            writerState[id] = std::to_string(newValue);
        }

        render();
        std::this_thread::sleep_for(std::chrono::milliseconds(writeDist(gen)));

        wrt.release();
    }

    {
        std::lock_guard<std::mutex> lock(mutexSem);
        writerState[id] = "finished";
    }
    render();
}

int main() {
    std::signal(SIGINT, handleSigint);

    readersCount = readPositive("Readers: ");
    writersCount = readPositive("Writers: ");

    readerState.assign(readersCount, "waiting");
    writerState.assign(writersCount, "waiting");

    render();

    std::vector<std::thread> threads;

    for (int i = 0; i < readersCount; ++i) {
        threads.emplace_back(reader, i);
    }

    for (int i = 0; i < writersCount; ++i) {
        threads.emplace_back(writer, i);
    }

    for (auto& t : threads) {
        t.join();
    }

    return 0;
}