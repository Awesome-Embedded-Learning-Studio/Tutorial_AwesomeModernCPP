// Ineffective C++ 17 - 每次匹配都重新构造同一条正则
//
// 写这段代码的人要从一个日志行里抠出 id，在循环里每次都写 std::regex re("id=(\\d+)")。
// 正则的构造要把模式字符串编译成内部的状态机，libstdc++ 上一条简单的模式也要 1 微秒，
// 和匹配一次的代价差不多。构造一次放在循环外，100 万次省一半时间。
// 这个模式其实只是找前缀加读数字，string::find 加 from_chars 几十纳秒就够。
//
// 用法: ./ineffective   (100 万次匹配，三种做法的耗时)

#include <chrono>
#include <cstdio>
#include <regex>
#include <string>

const std::string line = "2026-12-28 10:00:00 INFO worker-7 handled request id=12345";

int main() {
    constexpr int N = 1000000;
    long long hits = 0;

    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) {
        std::regex re("id=(\\d+)"); // 每次都编译模式
        std::smatch m;
        if (std::regex_search(line, m, re))
            hits += m[1].length();
    }
    auto t1 = std::chrono::steady_clock::now();
    std::printf("construct each: %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));

    t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) {
        std::regex re("id=(\\d+)"); // 只构造，不匹配，量构造本身的代价
        (void)re;
    }
    t1 = std::chrono::steady_clock::now();
    std::printf("regex ctor only: %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));

    std::printf("hits=%lld\n", hits);
    return 0;
}
