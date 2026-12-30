#include <cstddef>
#include <iostream>
#include <type_traits>

int main() {
    char c = 0x41;
    unsigned char u = 0x41;
    std::byte b{0x41};
    static_assert(std::is_same_v<decltype(u << 1), int>);
    static_assert(std::is_same_v<decltype(b << 1), std::byte>);
    std::cout << "stream: " << c << ' ' << u << " numbers: " << c + 1 << ' ' << u + 1 << '\n';
    std::cout << "byte: number=" << std::to_integer<int>(b)
              << " shift=" << std::to_integer<int>(b << 1)
              << " mask=" << std::to_integer<int>(b & std::byte{0x0f})
              << " less=" << (b < std::byte{0x42}) << '\n';
    u = 0x81;
    b = std::byte{0x81};
    std::cout << "high: unsigned_shift=" << (u << 1)
              << " byte_shift=" << std::to_integer<int>(b << 1) << '\n';
#ifdef ADD
    (void)(b + 1);
#elif defined(STREAM)
    std::cout << b;
#elif defined(MIXED_ORDER)
    (void)(b < 0x42);
#endif
}
