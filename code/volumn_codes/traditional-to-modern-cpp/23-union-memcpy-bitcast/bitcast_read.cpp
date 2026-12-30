/* std::bit_cast (C++20):编译期常量表达式,类型双边的 sizeof 和对齐要一样 */
#include <bit>
#include <cstdio>

int main() {
    float f = 1.0f;
    auto u = std::bit_cast<unsigned int>(f);
    std::printf("float 1.0f bits = 0x%x\n", u);
    constexpr float cf = 1.0f;
    constexpr auto cu = std::bit_cast<unsigned int>(cf); // 编译期就能算
    static_assert(cu == 0x3f800000);
    std::puts("static_assert passed: bit_cast works at compile time");
    return 0;
}
