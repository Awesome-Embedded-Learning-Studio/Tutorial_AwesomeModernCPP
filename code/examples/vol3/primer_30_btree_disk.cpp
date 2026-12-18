// primer 30「B 树与磁盘」配套实验
// 算一页能放多少页项，再算一棵 B 树装下 10 亿个 key 最矮和最挤各要几层
// 编译：g++ -std=c++23 -O2 primer_30_btree_disk.cpp -o primer_30_btree_disk

#include <cstdio>
#include <initializer_list>

int main() {
    std::printf("页大小  key 大小  指针大小  最多键数  最多孩子  最挤孩子  装 10 亿键的最矮高度  "
                "最挤高度\n");
    long long keys = 1000000000LL;
    for (int page : {4096, 16384}) {
        for (int keysz : {4, 8, 16}) {
            int ptrsz = 8;
            // 一个节点：header 16 字节 + m 根指针 + (m-1) 个键
            int m = (page - 16 + keysz) / (ptrsz + keysz);
            int max_keys = m - 1;
            int min_children = (m + 1) / 2;
            auto height = [&](long long capacity) {
                int h = 1;                // 叶子层
                long long cap = max_keys; // 根层最多 max_keys 个 key
                while (cap < keys) {
                    cap = cap * capacity + max_keys; // 每层往下乘孩子数
                    ++h;
                }
                return h;
            };
            int lowest = height(m);
            int fullest = height(min_children);
            std::printf("%6d %8d %8d %10d %10d %10d %18d %16d\n", page, keysz, ptrsz, max_keys, m,
                        min_children, lowest, fullest);
        }
    }
}
