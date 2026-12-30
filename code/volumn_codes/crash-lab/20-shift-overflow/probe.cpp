// 崩溃实验室 19 的对照:移位数和类型宽度的关系
//
// ./probe     看 1 << 31、1 << 32、1u << 31、1u << 32 各得什么
//             1 << 31 从 C++14 起就合法，得 INT_MIN（C++11 那版才算 UB）；1u << 31 一直合法
// 全部用 -O0 和 -O2 各编一遍，再加 -fsanitize=undefined 看 UBSan 报哪些

#include <cstdio>

int main() {
    std::printf("1<<31 =%d\n", 1 << 31);
    std::printf("1<<32 =%d\n", 1 << 32);
    std::printf("1u<<31=%u\n", 1u << 31);
    std::printf("1u<<32=%u\n", 1u << 32);
    return 0;
}
