// 崩溃实验室 20 的对照:编译器怎么拿「有符号数不溢出」做推理
//
// ./probe    看 f(INT_MAX) 得什么，再对照直接算 INT_MAX + 1 得什么
//
// int f(int x) { return x + 1 > x; } 数学上恒为 true（只要 x + 1 不溢出）。
// 编译器据此把 f 折叠成常量 1，连 -O0 都折（gdb 里看 f 的汇编就是 mov $1, %eax）。
// 可 x = INT_MAX 时 x + 1 是 UB，折叠的前提不成立，f(INT_MAX) 本该是 false。
// 同一个 INT_MAX，f 说 1，直接加说 -2147483648，两句话打架，这就是 UB 的样子。

#include <climits>
#include <cstdio>

int f(int x) {
    return x + 1 > x;
}

int main() {
    int big = INT_MAX;
    std::printf("f(INT_MAX) = %d\n", f(big));
    std::printf("(int)(INT_MAX + 1) = %d\n", big + 1);
    std::printf("(INT_MAX + 1) > INT_MAX ? %d\n", (big + 1) > big);
    return 0;
}
