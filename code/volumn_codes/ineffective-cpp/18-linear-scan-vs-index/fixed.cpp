// Ineffective C++ 19 的修法
//
// 查多次就先建索引，unordered_map 建好之后每次查询是 O(1)。

#include <chrono>
#include <cstdio>
#include <random>
#include <unordered_map>
#include <vector>

int main() {
    constexpr int N = 100000, Q = 200000;
    std::vector<int> data(N);
    std::vector<int> queries(Q);
    std::mt19937 rng(7);
    for (auto& x : data)
        x = static_cast<int>(rng() % 1000000);
    for (auto& q : queries)
        q = static_cast<int>(rng() % 1000000);

    long long hits = 0;
    auto t0 = std::chrono::steady_clock::now();
    std::unordered_map<int, int> idx;
    idx.reserve(N * 2);
    for (int i = 0; i < N; ++i)
        idx.emplace(data[i], i);
    auto t1 = std::chrono::steady_clock::now();
    std::printf("index build: %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));

    t0 = std::chrono::steady_clock::now();
    for (int q : queries) {
        if (idx.count(q))
            ++hits;
    }
    t1 = std::chrono::steady_clock::now();
    std::printf("index lookup x%d: %lld us\n", Q,
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    std::printf("hits=%lld\n", hits);
    return 0;
}
