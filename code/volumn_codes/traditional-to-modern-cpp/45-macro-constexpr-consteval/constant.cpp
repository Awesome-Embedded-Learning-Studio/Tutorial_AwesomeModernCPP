#include <cstdio>
#include <type_traits>
constexpr int N = 10;
constexpr int twice(int n) {
    return n * 2;
}
consteval int fixed(int n) {
    return n * 2;
}
static_assert(std::is_same_v<decltype(N), const int>);
int main(int argc, char**) {
    unsigned char buf[N];
    unsigned char wide[fixed(N)];
    std::printf("array=%zu wide=%zu runtime=%d\n", sizeof buf, sizeof wide, twice(argc));
}
