// Ineffective C++ 11 - 为小对象加了对象池，反而慢了四十多倍
//
// 4 个线程各循环 100 万次。这里量的是从创建线程到全部 join 的总耗时。
// 单个请求的延迟和进程的峰值常驻内存另见 requests.cpp。

#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>

#include "pools.h"

thread_local std::vector<std::unique_ptr<Task>> LocalPool::free_list;

template <class Acquire, class Release> long long bench(int T, int N, Acquire acq, Release rel) {
    std::vector<std::thread> ts;
    auto t0 = std::chrono::steady_clock::now();
    for (int t = 0; t < T; ++t) {
        ts.emplace_back([&, t] {
            for (int i = 0; i < N; ++i) {
                Task* p = acq();
                consume(p, t);
                rel(p);
            }
        });
    }
    for (auto& th : ts)
        th.join();
    auto t1 = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
}

int main() {
    constexpr int T = 4, N = 1000000;
    LockedPool pool;
    std::printf("T=%d N=%d each\n", T, N);
    std::printf("new/delete:  %lld us\n",
                bench(T, N, [] { return new Task(); }, [](Task* p) { delete p; }));
    std::printf("locked pool: %lld us\n",
                bench(T, N, [&] { return pool.acquire(); }, [&](Task* p) { pool.release(p); }));
    std::printf(
        "local pool:  %lld us\n",
        bench(T, N, [] { return LocalPool::acquire(); }, [](Task* p) { LocalPool::release(p); }));
    return 0;
}
