// Ineffective C++ 18 的修法
//
// 只要前 k 个有序，用 std::partial_sort，O(n log k)。

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <functional>
#include <random>
#include <vector>

int main() {
    constexpr int N = 10000000, K = 10;
    std::vector<int> data(N);
    std::mt19937 rng(42);
    for (auto& x : data)
        x = static_cast<int>(rng());

    long long sink = 0;
    auto v = data;
    auto t0 = std::chrono::steady_clock::now();
    std::partial_sort(v.begin(), v.begin() + K, v.end(), std::greater<int>()); // 只排前 K 个
    for (int i = 0; i < K; ++i)
        sink += v[i];
    auto t1 = std::chrono::steady_clock::now();
    std::printf("partial_sort: %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    std::printf("sink=%lld\n", sink);
    return 0;
}
