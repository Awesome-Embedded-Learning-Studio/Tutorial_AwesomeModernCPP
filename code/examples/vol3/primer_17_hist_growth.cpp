// primer 17 历史篇复现：本机 libstdc++ 的容量序列，与扩容因子 2 / 1.5 的总搬运量对比
// 编译：g++ -std=c++23 -O2 primer_17_hist_growth.cpp
#include <cstdio>
#include <vector>

// 数一数 n 次追加在给定增长因子下一共搬了多少个元素
static long long moved_elements(int n, double factor) {
    long long cap = 0;
    long long moves = 0;
    for (int i = 1; i <= n; ++i) {
        if (i > cap) {
            long long nc = (cap == 0) ? 1 : static_cast<long long>(cap * factor);
            if (nc < i) {
                nc = i;
            }
            moves += cap; // 扩容一次，旧缓冲里的元素全搬一遍
            cap = nc;
        }
    }
    return moves;
}

int main() {
    // 本机 libstdc++ 的真实容量序列：连追加 16 个，每次扩容打印一次
    std::vector<int> v;
    int last_cap = 0;
    std::printf("libstdc++ capacity sequence:");
    for (int i = 1; i <= 16; ++i) {
        v.push_back(i);
        if (static_cast<int>(v.capacity()) != last_cap) {
            std::printf(" %zu", v.capacity());
            last_cap = static_cast<int>(v.capacity());
        }
    }
    std::printf("\n");

    // 十万次追加，两种因子的总搬运量
    const int n = 100000;
    std::printf("n = %d\n", n);
    std::printf("factor 2.0 : moved = %lld\n", moved_elements(n, 2.0));
    std::printf("factor 1.5 : moved = %lld\n", moved_elements(n, 1.5));
    return 0;
}
