// Ineffective C++ 31 - 一个计数器，八个线程用 mutex 抢，换成 atomic 快 3.6 倍
//
// 写这段代码的人有一个共享计数器，八个线程各加一百万次，他用 mutex 保护每次 ++。
// 结果是对的(800 万)，可 mutex 加 lock_guard 要进内核等锁，335 毫秒。
// 换成 std::atomic<long> 的 fetch_add，结果还是 800 万，93 毫秒，快 3.6 倍。
// 先核对并发结果，再比吞吐:两版结果都是 800 万，比较才有意义。
//
// 用法: ./ineffective   (8 个线程各加 100 万次，mutex 版的耗时和结果)

#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

long counter = 0;
std::mutex m;

int main() {
    constexpr int T = 8, N = 1000000;
    auto t0 = std::chrono::steady_clock::now();
    std::vector<std::thread> ts;
    for (int t = 0; t < T; ++t) {
        ts.emplace_back([&] {
            for (int i = 0; i < N; ++i) {
                std::lock_guard<std::mutex> lk(m); // 每次 ++ 都拿锁放锁
                ++counter;
            }
        });
    }
    for (auto& th : ts)
        th.join();
    auto t1 = std::chrono::steady_clock::now();

    std::printf("mutex: %lld us, counter=%ld, correct=%s\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
                counter, counter == static_cast<long>(T) * N ? "yes" : "NO");
    return 0;
}
