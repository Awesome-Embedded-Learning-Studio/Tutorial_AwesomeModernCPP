// Ineffective C++ 31 的修法
//
// 计数器换 std::atomic，fetch_add 一条原子指令，不进内核。

#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>

std::atomic<long> counter{0};

int main() {
    constexpr int T = 8, N = 1000000;
    auto t0 = std::chrono::steady_clock::now();
    std::vector<std::thread> ts;
    for (int t = 0; t < T; ++t) {
        ts.emplace_back([&] {
            for (int i = 0; i < N; ++i) {
                counter.fetch_add(1); // 原子加，不进内核
            }
        });
    }
    for (auto& th : ts)
        th.join();
    auto t1 = std::chrono::steady_clock::now();

    long r = counter.load();
    std::printf("atomic: %lld us, counter=%ld, correct=%s\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
                r, r == static_cast<long>(T) * N ? "yes" : "NO");
    return 0;
}
