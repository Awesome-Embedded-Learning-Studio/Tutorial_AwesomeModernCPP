#include <climits>
#include <cstdio>
#include <utility>
static void compare(int x, unsigned y) {
    std::printf("%d %u as_unsigned=%u raw=%d fixed=%d\n", x, y, static_cast<unsigned>(x), x < y,
                std::cmp_less(x, y));
}
int main() {
    compare(-1, 1u);
    compare(-1, UINT_MAX);
    compare(0, 0u);
    compare(INT_MAX, UINT_MAX);
}
