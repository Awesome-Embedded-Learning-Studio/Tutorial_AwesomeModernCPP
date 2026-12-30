// Ineffective C++ 46 - 写了个任务调度器，4 个工作线程，比单线程还慢
//
// 写这段代码的人要把 10 万个小任务并行化，写了个调度器:
// 一个 mutex 保护的任务队列，工作线程从队列里 take，take 一次锁一次。
// 任务本身 100 纳秒，take 一次 300 纳秒(锁加队列操作)，管理比任务贵。
// 4 个线程抢一把锁，锁争用又让 take 更贵。
// 单线程 10 毫秒，调度器 4 线程 31 毫秒，慢 3 倍。
//
// 用法: ./ineffective [T]   (T 是工作线程数,默认 4)

#include <chrono>
#include <condition_variable>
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

struct Scheduler {
    std::mutex m;
    std::condition_variable cv;
    std::deque<std::function<void()>> queue;
    bool stop = false;

    void submit(std::function<void()> f) {
        {
            std::lock_guard<std::mutex> lk(m);
            queue.push_back(std::move(f));
        }
        cv.notify_one();
    }
    void worker() {
        while (true) {
            std::function<void()> f;
            {
                std::unique_lock<std::mutex> lk(m);
                cv.wait(lk, [&] { return stop || !queue.empty(); });
                if (stop && queue.empty())
                    return;
                f = std::move(queue.front());
                queue.pop_front();
            }
            f();
        }
    }
};

int main(int argc, char** argv) {
    constexpr int N = 100000;
    int T = argc > 1 ? std::atoi(argv[1]) : 4;

    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i)
        small_task(i);
    auto t1 = std::chrono::steady_clock::now();

    Scheduler s;
    std::vector<std::thread> ts;
    for (int t = 0; t < T; ++t)
        ts.emplace_back([&] { s.worker(); });
    auto t2 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i)
        s.submit([i] { small_task(i); });
    {
        std::lock_guard<std::mutex> lk(s.m);
        s.stop = true;
    }
    s.cv.notify_all();
    for (auto& th : ts)
        th.join();
    auto t3 = std::chrono::steady_clock::now();

    auto us = [](auto d) {
        return static_cast<long long>(
            std::chrono::duration_cast<std::chrono::microseconds>(d).count());
    };
    std::printf("single thread: %lld us\n", us(t1 - t0));
    std::printf("scheduler T=%d: %lld us (%.1fx slower)\n", T, us(t3 - t2),
                static_cast<double>(us(t3 - t2)) / us(t1 - t0));
    return 0;
}
