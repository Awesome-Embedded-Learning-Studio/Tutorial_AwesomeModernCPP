// 崩溃实验室 16 的对照:元素个数、相等程度、比较器三者怎么影响结局
#include <cstring>
//
// ./probe n mode   n 是元素个数,mode 是 equal(全相等)、two(两种值)、distinct(全不同)
//
// 全相等 + <= 才稳定复现;元素不同时 <= 和 < 的结果一样,bug 藏着。

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>

int main(int argc, char** argv) {
    int n = argc > 1 ? std::atoi(argv[1]) : 100;
    const char* mode = argc > 2 ? argv[2] : "equal";
    std::vector<int> v(n);
    for (int i = 0; i < n; ++i) {
        if (std::strcmp(mode, "two") == 0)
            v[i] = i % 2;
        else if (std::strcmp(mode, "distinct") == 0)
            v[i] = i;
        else
            v[i] = 7;
    }
    auto bad = [](int a, int b) { return a <= b; };
    std::sort(v.begin(), v.end(), bad);
    std::printf("n=%d mode=%s first=%d\n", n, mode, v.front());
    return 0;
}
