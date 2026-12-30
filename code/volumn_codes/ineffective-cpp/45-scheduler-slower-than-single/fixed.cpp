// Ineffective C++ 46 的修法
//
// 任务太小就批量:submit 1000 个一批，工作线程 take 一批，锁的次数除以 1000。

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

volatile long long sink = 0;

void small_task(int i) {
    sink += static_cast<long long>(i) * i;
}

struct BatchScheduler {
    std::mutex m;
    std::deque<std::vector<std::function<void()>>> queue;

    void submit_batch(std::vector<std::function<void()>> batch) {
        std::lock_guard<std::mutex> lk(m);
        queue.push_back(std::move(batch));
    }
    void worker() {
        while (true) {
            std::vector<std::function<void()>> batch;
            {
                std::lock_guard<std::mutex> lk(m);
                if (queue.empty())
                    return;
                batch = std::move(queue.front());
                queue.pop_front();
            }
            for (auto& f : batch)
                f();
        }
    }
};

int main(int argc, char** argv) {
    constexpr int N = 100000, B = 1000;
    int T = argc > 1 ? std::atoi(argv[1]) : 4;

    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i)
        small_task(i);
    auto t1 = std::chrono::steady_clock::now();

    BatchScheduler s;
    std::vector<std::thread> ts;
    auto t2 = std::chrono::steady_clock::now();
    for (int b = 0; b < N; b += B) {
        std::vector<std::function<void()>> batch;
        batch.reserve(B);
        for (int i = b; i < b + B && i < N; ++i)
            batch.emplace_back([i] { small_task(i); });
        s.submit_batch(std::move(batch));
    }
    for (int t = 0; t < T; ++t)
        ts.emplace_back([&] { s.worker(); });
    for (auto& th : ts)
        th.join();
    auto t3 = std::chrono::steady_clock::now();

    auto us = [](auto d) {
        return static_cast<long long>(
            std::chrono::duration_cast<std::chrono::microseconds>(d).count());
    };
    std::printf("single thread:    %lld us\n", us(t1 - t0));
    std::printf("batch T=%d:       %lld us (%.2fx)\n", T, us(t3 - t2),
                static_cast<double>(us(t3 - t2)) / us(t1 - t0));
    return 0;
}
