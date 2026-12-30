/*
 * 验证：Linux 上三种 Task 分配方式的峰值 RSS、池中剩余对象数和请求延迟。
 * 背景：每次只借一个对象的循环反映不出大批对象用完后的内存占用。
 * 预期：两个池都留着整批 Task，直接 delete 的版本不留。耗时和 RSS 以实测为准。
 * 编译：g++ -std=c++17 -O2 -pthread requests.cpp sink.cpp -o /tmp/pool_requests
 * 运行：/tmp/pool_requests direct  （另两次分别传 locked 和 local）
 * 参考：https://man7.org/linux/man-pages/man2/getrusage.2.html
 * 编译器：GCC 16.2.1
 */
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <numeric>
#include <string_view>
#include <thread>
#include <vector>

#include <pthread.h>
#include <sys/resource.h>

#include "pools.h"

thread_local std::vector<std::unique_ptr<Task>> LocalPool::free_list;

constexpr int kWorkers = 4;
constexpr int kBurst = 65536;
constexpr int kPerRequest = 32;
constexpr int kRequests = 10000;
using Clock = std::chrono::steady_clock;

template <class Acquire, class Release, class Count>
int run(const char* name, Acquire acquire, Release release, Count count) {
    std::vector<long long> ns(kWorkers * kRequests);
    std::array<std::size_t, kWorkers> kept{};
    std::array<std::thread, kWorkers> workers;
    pthread_barrier_t barrier;
    if (pthread_barrier_init(&barrier, nullptr, kWorkers) != 0) {
        std::fputs("pthread_barrier_init failed\n", stderr);
        return 1;
    }

    for (int t = 0; t < kWorkers; ++t) {
        workers[t] = std::thread([&, t] {
            std::vector<Task*> tasks(kBurst);
            auto take = [&](int n) {
                for (int i = 0; i < n; ++i) {
                    tasks[i] = acquire();
                    consume(tasks[i], t);
                }
            };
            auto give_back = [&](int n) {
                for (int i = 0; i < n; ++i)
                    release(tasks[i]);
            };

            take(kBurst);
            // 等所有线程都拿到整批对象再归还，防止共享池提前复用它们。
            pthread_barrier_wait(&barrier);
            give_back(kBurst);
            pthread_barrier_wait(&barrier);

            for (int i = 0; i < kRequests; ++i) {
                auto start = Clock::now();
                take(kPerRequest);
                give_back(kPerRequest);
                auto elapsed = Clock::now() - start;
                ns[t * kRequests + i] =
                    std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
            }

            // 共享池已不再读写。各线程退出前先数自己的空闲对象。
            pthread_barrier_wait(&barrier);
            kept[t] = count(t);
        });
    }
    for (auto& worker : workers)
        worker.join();
    pthread_barrier_destroy(&barrier);

    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0) {
        std::perror("getrusage");
        return 1;
    }
    auto retained = std::accumulate(kept.begin(), kept.end(), std::size_t{0});
    std::sort(ns.begin(), ns.end());
    auto percentile = [&](int p) { return ns[(ns.size() * p + 99) / 100 - 1]; };
    std::printf("%s peak_KiB=%ld kept=%zu kept_bytes=%zu p50_ns=%lld p99_ns=%lld\n", name,
                usage.ru_maxrss, retained, retained * sizeof(Task), percentile(50), percentile(99));
    return 0;
}

int main(int argc, char** argv) {
    std::string_view mode = argc == 2 ? argv[1] : "";
    if (mode == "direct") {
        return run(
            "direct", [] { return new Task(); }, [](Task* p) { delete p; }, [](int) { return 0; });
    }
    if (mode == "locked") {
        LockedPool pool;
        return run(
            "locked", [&] { return pool.acquire(); }, [&](Task* p) { pool.release(p); },
            [&](int t) { return t == 0 ? pool.free_list.size() : 0; });
    }
    if (mode == "local") {
        return run(
            "local", [] { return LocalPool::acquire(); }, [](Task* p) { LocalPool::release(p); },
            [](int) { return LocalPool::free_list.size(); });
    }
    std::fputs("usage: pool_requests direct|locked|local\n", stderr);
    return 2;
}
