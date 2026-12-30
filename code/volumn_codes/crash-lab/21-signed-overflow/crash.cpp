// 崩溃实验室 20 - 有符号整数溢出
//
// INT_MAX + 1 在数学上是 2147483648，int 装不下，标准说这是未定义行为。
// g++ 和 clang++ 的 -O0、-O2 下都打出 -2147483648，看着像环绕，可那是编译器碰巧的做法，不是保证。
// -Wall -Wextra 对这个零警告：溢出走的是变量，编译器没有常量可折叠，-Woverflow 管不到。
// UBSan 一开就报 runtime error。
// 真正的危险在优化器拿它做推理：编译器可以假设有符号数永不溢出，probe.cpp 里 x + 1 > x 被折成常量
// true， 连 -O0 都折。

#include <climits>
#include <cstdio>

int main() {
    int x = INT_MAX;
    std::printf("INT_MAX + 1 = %d\n", x + 1);
    int y = INT_MIN;
    std::printf("INT_MIN - 1 = %d\n", y - 1);
    return 0;
}
