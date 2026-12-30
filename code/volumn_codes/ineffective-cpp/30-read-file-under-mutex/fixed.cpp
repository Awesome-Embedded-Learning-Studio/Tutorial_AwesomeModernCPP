// Ineffective C++ 30 的修法
//
// 只读文件不需要锁，锁挪走(或者只保护真正共享的计数器)。

#include <chrono>
#include <cstdio>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

void write_file() {
    std::ofstream f("cfg.bin", std::ios::binary);
    char buf[4096] = {};
    f.write(buf, 4096);
}

std::string read_unlocked() {
    std::ifstream f("cfg.bin", std::ios::binary);
    std::string s(4096, '\0');
    f.read(&s[0], 4096);
    std::this_thread::sleep_for(std::chrono::microseconds(200));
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
                read_unlocked();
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
    std::printf("unlocked: wall %lld us, avg per read %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
                total / (T * N));
    return 0;
}
