#include <cstdio>

int main() {
    int value = 2147483647; // INT_MAX
    value = value + 1;      // 有符号溢出：未定义行为
    std::printf("%d\n", value);
    return 0;
}
