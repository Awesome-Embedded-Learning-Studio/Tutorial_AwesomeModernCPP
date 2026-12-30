// Ineffective C++ 17 的修法
//
// 正则构造一次放循环外。这个模式简单到 find 加 from_chars 就够，连正则都不用。

#include <charconv>
#include <chrono>
#include <cstdio>
#include <regex>
#include <string>

const std::string line = "2026-12-28 10:00:00 INFO worker-7 handled request id=12345";

int main() {
    constexpr int N = 1000000;
    long long hits = 0;

    std::regex re("id=(\\d+)"); // 构造一次
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) {
        std::smatch m;
        if (std::regex_search(line, m, re))
            hits += m[1].length();
    }
    auto t1 = std::chrono::steady_clock::now();
    std::printf("construct once: %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));

    t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) {
        size_t p = line.find("id=");
        if (p != std::string::npos) {
            int id = 0;
            std::from_chars(line.data() + p + 3, line.data() + line.size(), id);
            hits += id;
        }
    }
    t1 = std::chrono::steady_clock::now();
    std::printf("find+from_chars: %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));

    std::printf("hits=%lld\n", hits);
    return 0;
}
