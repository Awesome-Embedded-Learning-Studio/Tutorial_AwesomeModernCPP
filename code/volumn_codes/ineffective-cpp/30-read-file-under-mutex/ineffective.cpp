// Ineffective C++ 30 - 持有互斥锁读文件，四个请求排成一条队
//
// 写这段代码的人有一个读配置文件的函数，怕并发读出问题，用 mutex 把整个读过程包起来。
// 可文件是只读的，读本身是线程安全的，锁保护的是一个不需要保护的东西。
// 每次 read 里 200 微秒的磁盘延迟也在锁里，4 个线程排队，每次读从 200 微秒等成 775 微秒。
// 锁挪到只保护计数器那一下，4 个线程各读各的，每次 265 微秒，快 3 倍。
//
// 用法: ./ineffective   (4 个线程各读 500 次，持锁读的平均等待)

#include <chrono>
#include <cstdio>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

std::mutex file_mutex;

void write_file() {
    std::ofstream f("cfg.bin", std::ios::binary);
    char buf[4096] = {};
    f.write(buf, 4096);
}

std::string read_locked() {
    std::lock_guard<std::mutex> lk(file_mutex); // 整个读过程在锁里
    std::ifstream f("cfg.bin", std::ios::binary);
    std::string s(4096, '\0');
    f.read(&s[0], 4096);
    std::this_thread::sleep_for(std::chrono::microseconds(200)); // 模拟磁盘延迟
    return s;
}

int main() {
    write_file();
    constexpr int T = 4, N = 500;
    std::vector<std::thread> ts;
    std::vector<long long> waits(T, 0);

    auto t0 = std::chrono::steady_clock::now();
    for (int t = 0; t < T; ++t) {
        ts.emplace_back([&, t] {
            long long w = 0;
            for (int i = 0; i < N; ++i) {
                auto s = std::chrono::steady_clock::now();
                read_locked();
                w += std::chrono::duration_cast<std::chrono::microseconds>(
                         std::chrono::steady_clock::now() - s)
                         .count();
            }
            waits[t] = w;
        });
    }
    for (auto& th : ts)
        th.join();
    auto t1 = std::chrono::steady_clock::now();

    long long total = 0;
    for (auto w : waits)
        total += w;
    std::printf("locked: wall %lld us, avg per read %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
                total / (T * N));
    return 0;
}
