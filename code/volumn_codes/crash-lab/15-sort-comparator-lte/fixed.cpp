// 崩溃实验室 16 的修法
//
// 比较器改成严格弱序:a < b。相等元素返回 false,sort 的分区才不会越界。

#include <algorithm>
#include <cstdio>
#include <vector>

int main() {
    std::vector<int> v(100, 7);
    std::sort(v.begin(), v.end(), [](int a, int b) { return a < b; });
    std::printf("first=%d size=%zu\n", v.front(), v.size());
    return 0;
}
