// Ineffective C++ 29 - 给整个函数加锁，四个线程排成一条队
//
// 写这段代码的人有一个处理函数，里面 10 微秒计算加 50 微秒等 IO，四个线程各跑一万次。
// 他怕共享状态撞，把整个函数用 lock_guard 包起来。可 IO 等待那 50 微秒也在锁里，
// 四个线程只能排队，一个等 IO 的时候其他三个干等。4 个线程跑了 4.8 秒，和一个线程差不多。
// 只锁共享状态(sink)，IO 在锁外，四个线程各等各的，1.1 秒，快 4.3 倍。
//
// 用法: ./ineffective   (4 个线程各一万次，整个函数加锁的耗时)

#include <chrono>
#include <cstdio>
#include <mutex>
#include <thread>
#include <vector>

volatile long long sink = 0;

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
    std::mutex m;

    auto t0 = std::chrono::steady_clock::now();
    std::vector<std::thread> ts;
    for (int t = 0; t < T; ++t) {
        ts.emplace_back([&] {
            for (int i = 0; i < N; ++i) {
                std::lock_guard<std::mutex> lk(m); // 整个函数体都在锁里
                sink += compute(i);
                io_wait(); // 等 IO 也占着锁
            }
        });
    }
    for (auto& th : ts)
        th.join();
    auto t1 = std::chrono::steady_clock::now();

    std::printf("lock whole function: %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    return 0;
}
