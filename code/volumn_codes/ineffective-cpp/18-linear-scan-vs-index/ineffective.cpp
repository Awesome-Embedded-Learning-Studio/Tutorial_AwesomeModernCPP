// Ineffective C++ 19 - 查了二十万次，每次都从头遍历
//
// 写这段代码的人有一个十万个元素的 vector，要判断二十万个随机 key 在不在里面。
// 他每次都 std::find 从头扫，十万个元素平均扫五万个，二十万次下来 2.6 秒。
// 建一个 unordered_map 索引只要 3 毫秒，之后每次查询几十纳秒，二十万次 2.4 毫秒。
// 索引 4 毫秒的建造成本，查 300 次就赚回来了。
//
// 用法: ./ineffective   (十万个元素查二十万次，线性扫描的耗时)

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <random>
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
    for (int q : queries) {
        if (std::find(data.begin(), data.end(), q) != data.end())
            ++hits; // 每次从头扫
    }
    auto t1 = std::chrono::steady_clock::now();
    std::printf("linear find x%d: %lld us\n", Q,
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    std::printf("hits=%lld\n", hits);
    return 0;
}
