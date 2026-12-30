// Ineffective C++ 11 的修法
//
// 这里只用 Task 的 id，用完就 delete，不再由程序维护共享的空闲列表。
// 分配器仍可能缓存释放的内存，不能由 delete 的次数推算常驻内存。

#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>

#include "task.h"

int main() {
    constexpr int T = 4, N = 1000000;
    std::vector<std::thread> ts;
    auto t0 = std::chrono::steady_clock::now();
    for (int t = 0; t < T; ++t) {
        ts.emplace_back([t, N] {
            for (int i = 0; i < N; ++i) {
                Task* p = new Task();
                consume(p, t);
                delete p;
            }
        });
    }
    for (auto& th : ts)
        th.join();
    auto t1 = std::chrono::steady_clock::now();
    std::printf("T=%d N=%d each\n", T, N);
    std::printf("new/delete: %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    return 0;
}
