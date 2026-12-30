#include <climits>
#include <cstdio>
#include <utility>
#ifdef USE_GSL
#    include <gsl/narrow>
#endif
void convert(long n) {
    std::printf("n=%ld in_range=%d", n, std::in_range<int>(n));
#ifdef USE_GSL
    try {
        int value = gsl::narrow<int>(n);
        std::printf(" narrow=%d", value);
    } catch (const gsl::narrowing_error&) {
        std::printf(" narrowing_error");
    }
#endif
    std::puts("");
}
int main() {
    convert(INT_MAX);
    convert((long)INT_MAX + 1L);
}
