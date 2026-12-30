#include <cinttypes>
#include <cstdio>
#include <utility>

template <class T> void swap_values(T& a, T& b) {
    std::swap(a, b);
}

int main() {
    std::uint32_t x = 42, y = 7;
    swap_values(x, y);
    std::printf("C++: %" PRIu32 " %" PRIu32 "\n", x, y);
#ifdef MIXED
    std::uint32_t count = 42;
    float scale = 1.5f;
    swap_values(count, scale);
#endif
}
