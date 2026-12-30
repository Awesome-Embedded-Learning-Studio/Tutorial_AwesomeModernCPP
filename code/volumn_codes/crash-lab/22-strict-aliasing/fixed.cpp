// 11 - 严格别名的修法
//
// 思路:真要把一段字节当成另一种类型来读，走标准给的通道，memcpy 或者 C++20 的 std::bit_cast，
// 让编译器知道这块内存被当成了字节流。想改一个对象的位模式，就老老实实写回它自己的类型。

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>

// 修法一:memcpy 把字节复制进一个有正确类型的新对象
float bits_as_float(std::uint32_t bits) {
    float f;
    std::memcpy(&f, &bits, sizeof f);
    return f;
}

// 修法二:C++20 的 std::bit_cast，编译期就能做，语义和 memcpy 一样明确
constexpr float kBitsAsFloat = std::bit_cast<float>(0x3f800000u); // 1.0f 的位模式

// 修法三:要改一个 int 的四个字节，仍然通过 int 自己写
int clear_through_int() {
    int x = 1;
    x = 0;
    return x;
}

int main() {
    std::printf("fix 1: 0x3f800000 as float = %f\n", bits_as_float(0x3f800000u));
    std::printf("fix 2: bit_cast at compile time = %f\n", kBitsAsFloat);
    std::printf("fix 3: int written through its own type = %d\n", clear_through_int());
    std::printf("every access goes through its own type, exit code will be 0\n");
    return 0;
}
