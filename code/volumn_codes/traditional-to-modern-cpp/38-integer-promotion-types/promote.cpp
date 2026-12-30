#include <cstdint>
#include <cstdio>
#include <type_traits>
int main() {
    std::int8_t a = 120;
    std::uint8_t u = 200;
    std::printf("width=%zu,%zu signed=%d\n", sizeof a, sizeof(a + 1), std::is_signed_v<char>);
    std::printf("sum=%d int=%d product=%d int=%d\n", a + a, std::is_same_v<decltype(a + a), int>,
                u * u, std::is_same_v<decltype(u * u), int>);
}
