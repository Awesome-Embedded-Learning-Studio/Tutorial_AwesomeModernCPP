#pragma once

#include <array>
#include <atomic>
#include <cstdio>
#include <string>
#include <thread>

// 两个程序都只读写 timeout，主线程不参与读取。
inline const std::string kTimeout = "timeout";

int get_config();
void update_config(int value);

inline int run_demo(int expected_after) {
    constexpr int kWorkers = 4;
    struct Readings {
        int cold;
        int hot;
        int after;
        int again;
    };
    std::array<Readings, kWorkers> seen{};
    std::array<std::thread, kWorkers> workers;
    std::atomic<int> ready{0};
    std::atomic<bool> updated{false};

    for (int i = 0; i < kWorkers; ++i) {
        workers[i] = std::thread([&, i] {
            seen[i].cold = get_config();
            seen[i].hot = get_config();
            ready.fetch_add(1);
            while (!updated.load(std::memory_order_acquire)) {
                std::this_thread::yield();
            }
            seen[i].after = get_config();
            seen[i].again = get_config();
        });
    }

    // 保留这批线程和它们的缓存，等四份副本都填好再更新。
    while (ready.load() != kWorkers) {
        std::this_thread::yield();
    }
    update_config(99);
    updated.store(true, std::memory_order_release);
    for (auto& worker : workers) {
        worker.join();
    }

    int fresh = 0;
    bool matched = true;
    for (int i = 0; i < kWorkers; ++i) {
        const auto& r = seen[i];
        std::printf("worker %d: cold=%d hot=%d after=%d again=%d\n", i, r.cold, r.hot, r.after,
                    r.again);
        if (r.after == 99) {
            ++fresh;
        }
        if (r.cold != 42 || r.hot != 42 || r.after != expected_after || r.again != expected_after) {
            matched = false;
        }
    }
    std::printf("threads that saw the new value: %d of %d\n", fresh, kWorkers);
    return matched ? 0 : 1;
}
