#include <cstdio>
#include <span>
#include <stdexcept>

int f(std::span<int> s) {
    int sum = 0;
    for (int value : s)
        sum += value;
    return sum;
}

int main() {
    int a[] = {1, 2, 3, 4, 5};
    std::span<int> all = a;
    auto middle = all.subspan(1, 3);
    std::printf("span: empty=%d middle=%d all=%d\n", f({}), f(middle), f(a));
    std::printf("middle: size=%zu last=%d next_in_array=%d\n", middle.size(), middle[2], a[4]);
#ifdef BAD_INDEX
    // Compile only. Index 3 is outside the subview, even though a[4] exists.
    return middle[3];
#endif
#if defined(CHECK_AT) || __cpp_lib_span >= 202311L
    try {
        (void)middle.at(3);
    } catch (const std::out_of_range&) {
        std::puts("at(3): out_of_range");
        return 0;
    }
    return 1;
#endif
}
