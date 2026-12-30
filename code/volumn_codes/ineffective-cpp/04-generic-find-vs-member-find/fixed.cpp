// Ineffective C++ 13 的修法
//
// 关联容器用成员 find，别用通用算法。
// 有 C++14 的话，map<std::string, int, std::less<>> 开透明查找，
// find(const char*) 不再构造临时 string。

#include <chrono>
#include <cstdio>
#include <map>
#include <string>

int main() {
    std::map<std::string, int, std::less<>> m; // 透明比较器
    for (int i = 0; i < 10000; ++i)
        m["key_" + std::to_string(i)] = i;

    const char* names[] = {"key_1", "key_5000", "key_9999"};
    constexpr int N = 1000000;
    long long hits = 0;

    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) {
        const char* k = names[i % 3];
        auto it = m.find(k); // 不构造临时 string
        if (it != m.end())
            ++hits;
    }
    auto t1 = std::chrono::steady_clock::now();

    std::printf("m.find (transparent): %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    std::printf("hits=%lld\n", hits);
    return 0;
}
