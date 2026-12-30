// Ineffective C++ 20 的修法
//
// erase-remove 惯用法:remove 把要留的往前挪，返回新末尾，erase 一次截掉。

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <random>
#include <vector>

int main() {
    constexpr int N = 100000;
    std::mt19937 rng(3);
    std::vector<int> data(N);
    for (auto& x : data)
        x = static_cast<int>(rng() % 10);

    auto t0 = std::chrono::steady_clock::now();
    data.erase(std::remove(data.begin(), data.end(), 3), data.end());
    auto t1 = std::chrono::steady_clock::now();
    std::printf("erase-remove: %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    std::printf("size=%zu\n", data.size());
    return 0;
}
