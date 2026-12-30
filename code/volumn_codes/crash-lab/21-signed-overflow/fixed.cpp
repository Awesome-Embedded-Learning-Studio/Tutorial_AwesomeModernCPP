// 崩溃实验室 20 的修法
//
// 无符号类型的溢出是有定义的（模运算），要环绕就用 unsigned。
// 要检测有符号溢出，用 __builtin_add_overflow（GCC 和 clang 都有），溢出时返回 true。
// 注意溢出时第三个参数照样会被写入（实测写的是环绕值），所以得先看返回值再用它。

#include <cstdio>
#include <limits>

int main() {
    int x = std::numeric_limits<int>::max();
    int r = 0;
    if (__builtin_add_overflow(x, 1, &r)) {
        std::printf("INT_MAX + 1 overflows, builtin wrote %d into r, do not use it\n", r);
    }
    unsigned u = std::numeric_limits<unsigned>::max();
    std::printf("UINT_MAX + 1 = %u (defined, wraps)\n", u + 1);
    return 0;
}
