// Ineffective C++ 20 - 批量删除元素，循环里调 erase 搬了一万回
//
// 写这段代码的人要从十万个元素里删掉所有等于 3 的，循环里挨个 erase。
// vector::erase(it) 每次都把 it 后面的元素整体往前搬一格，一万个 3 分散在十万个里，
// 每次 erase 平均搬五万个，总共搬了五亿次，28 毫秒。
// erase-remove 惯用法扫一遍，只搬该搬的，113 微秒，快 250 倍。
//
// 用法: ./ineffective   (十万个元素删一万个，循环 erase 的耗时)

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
        x = static_cast<int>(rng() % 10); // 十分之一是 3

    long long erased = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (auto it = data.begin(); it != data.end();) {
        if (*it == 3) {
            it = data.erase(it); // 每次都搬后面的
            ++erased;
        } else {
            ++it;
        }
    }
    auto t1 = std::chrono::steady_clock::now();
    std::printf("erase-in-loop: %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    std::printf("erase calls=%lld size=%zu\n", erased, data.size());
    return 0;
}
