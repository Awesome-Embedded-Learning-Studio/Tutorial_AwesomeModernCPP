#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>

std::mutex m;
std::atomic<int> ready = 0;
std::atomic<bool> go = false;
int shared = 0;

void bump() {
    ready.fetch_add(1);
    while (!go.load()) {
    }
    std::lock_guard<std::mutex> lock(m);
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    for (int i = 0; i < 3; ++i) {
        shared += 1;
    }
}

int main() {
    std::thread t1(bump);
    std::thread t2(bump);
    while (ready.load() < 2) {
    }
    go.store(true);
    t1.join();
    t2.join();
    std::printf("shared %d\n", shared);
}
