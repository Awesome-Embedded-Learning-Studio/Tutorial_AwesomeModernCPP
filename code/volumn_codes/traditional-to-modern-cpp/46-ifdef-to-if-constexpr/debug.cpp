#include <cstdio>
#ifdef DEBUG
constexpr bool debug = true;
#else
constexpr bool debug = false;
#endif
template <bool Enabled, class T> void trace(T sink) {
    if constexpr (Enabled)
        sink("trace");
}
int main() {
    if constexpr (debug) {
        std::puts("trace");
    }
    trace<false>(42);
    std::puts("done");
}
