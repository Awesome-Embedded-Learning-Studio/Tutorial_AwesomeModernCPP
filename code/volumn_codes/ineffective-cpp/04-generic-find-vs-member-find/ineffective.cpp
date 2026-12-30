// Ineffective C++ 13 - 在 map 上用 std::find_if，线性扫了一万条
//
// 写这段代码的人要按字符串找 map 里的键，没想起来 map 有自己的 find，
// 顺手用 std::find_if 配一个 lambda，lambda 里还拿 const char* 和 string 比。
// std::find_if 不知道 map 是有序的，只能从头扫到尾，10000 条平均扫 5000 条。
// map 自己的 find 走红黑树，14 次比较就到了。100 万次查询差 500 多倍。
// 另外每次比较 const char* 都要转成临时 string，又多了一百万次构造。
//
// 用法: ./ineffective   (10000 个键，各查 100 万次)

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <map>
#include <string>

int main() {
    std::map<std::string, int> m;
    for (int i = 0; i < 10000; ++i)
        m["key_" + std::to_string(i)] = i;

    const char* names[] = {"key_1", "key_5000", "key_9999"};
    constexpr int N = 1000000;
    long long hits = 0;

    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) {
        const char* k = names[i % 3];
        auto it = std::find_if(m.begin(), m.end(), // 线性扫
                               [&](const auto& p) { return p.first == k; });
        if (it != m.end())
            ++hits;
    }
    auto t1 = std::chrono::steady_clock::now();

    for (int i = 0; i < N; ++i) {
        const char* k = names[i % 3];
        auto it = m.find(k); // 红黑树，O(log n)
        if (it != m.end())
            ++hits;
    }
    auto t2 = std::chrono::steady_clock::now();

    std::printf("std::find_if: %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    std::printf("m.find:       %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t2 - t1).count()));
    std::printf("hits=%lld\n", hits);
    return 0;
}
