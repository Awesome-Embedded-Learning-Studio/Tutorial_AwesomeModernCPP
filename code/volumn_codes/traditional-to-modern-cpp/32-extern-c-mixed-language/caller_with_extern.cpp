// 正确:include 的头里有 extern "C"，符号名对上
#include "mathlib.h"
#include <cstdio>

int main() {
    int r = math_add(2, 3);
    std::printf("math_add(2,3)=%d g_calls=%d\n", r, g_calls);
    return 0;
}
