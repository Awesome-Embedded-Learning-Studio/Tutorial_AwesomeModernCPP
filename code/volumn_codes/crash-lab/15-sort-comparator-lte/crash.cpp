// 崩溃实验室 16 - sort 的比较器写成了 <=
//
// 100 个相等的元素,比较器写成 a <= b。
// 严格弱序要求 comp(a,a) 为 false,<= 对相等元素返回 true,违反了这条。
// libstdc++ 的 __unguarded_partition 会把迭代器推过边界,堆越界读。
// 不开 ASAN 退出码 0,首元素变成 0。开 ASAN 报 heap-buffer-overflow。

#include <algorithm>
#include <cstdio>
#include <vector>

int main() {
    std::vector<int> v(100, 7);
    std::sort(v.begin(), v.end(), [](int a, int b) { return a <= b; });
    std::printf("first=%d size=%zu\n", v.front(), v.size());
    return 0;
}
