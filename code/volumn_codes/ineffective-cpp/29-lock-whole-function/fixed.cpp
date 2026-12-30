// Ineffective C++ 29 的修法
//
// 只锁共享状态，IO 在锁外。这里 sink 换成 atomic，连锁都省了。

#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>
#include <vector>

std::atomic<long long> sink{0};

long long compute(int i) {
    long long s = 0;
    for (int k = 0; k < 3000; ++k)
        s += static_cast<long long>(k) * i;
    return s;
}
void io_wait() {
    std::this_thread::sleep_for(std::chrono::microseconds(50));
}

int main() {
    constexpr int T = 4, N = 10000;

    auto t0 = std::chrono::steady_clock::now();
    std::vector<std::thread> ts;
    for (int t = 0; t < T; ++t) {
        ts.emplace_back([&] {
            for (int i = 0; i < N; ++i) {
                long long s = compute(i); // 计算在锁外
                io_wait();                // IO 在锁外
                sink += s;                // 只有共享状态那一下是原子的
            }
        });
    }
    for (auto& th : ts)
        th.join();
    auto t1 = std::chrono::steady_clock::now();

    std::printf("lock shared only: %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    return 0;
}
