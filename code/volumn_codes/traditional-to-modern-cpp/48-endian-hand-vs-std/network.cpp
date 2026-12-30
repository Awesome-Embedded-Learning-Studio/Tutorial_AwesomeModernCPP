#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
using Bytes = std::array<unsigned char, 4>;
void show(Bytes bytes) {
    for (unsigned i = 0; i < 4; ++i)
        std::printf("%02x%c", (unsigned)bytes[i], i == 3 ? '\n' : ' ');
}
int main() {
    using std::endian;
    constexpr std::uint32_t x = 0x12345678u;
    static_assert(endian::native == endian::little || endian::native == endian::big,
                  "mixed endian");
    constexpr bool little = endian::native == endian::little;
    std::puts(little ? "little" : "big");
    show(std::bit_cast<Bytes>(x));
    constexpr auto n = little ? std::byteswap(x) : x;
    show(std::bit_cast<Bytes>(n));
    static_assert(std::bit_cast<Bytes>(n) == Bytes{0x12, 0x34, 0x56, 0x78});
}
