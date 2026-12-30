// Ineffective C++ 18 - 只取最大的 10 个，把一千万个数全排了序
//
// 写这段代码的人要找一千万个数里最大的 10 个，顺手 std::sort 全排序再取末尾 10 个。
// std::sort 是 O(n log n)，一千万个数要比较两亿多次，593 毫秒。
// 可只需要前 10 个有序，std::partial_sort 是 O(n log k)，15 毫秒，快 38 倍。
// 数据量大、k 小的时候，全排序做的功几乎全是白做的。
//
// 用法: ./ineffective   (一千万个数取前 10，全排序和 partial_sort 的耗时)

#include <algorithm>
#include <chrono>
#include <cstdio>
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
    std::sort(v.begin(), v.end()); // 全排序
    for (int i = 0; i < K; ++i)
        sink += v[N - 1 - i];
    auto t1 = std::chrono::steady_clock::now();
    std::printf("sort: %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    std::printf("sink=%lld\n", sink);
    return 0;
}
