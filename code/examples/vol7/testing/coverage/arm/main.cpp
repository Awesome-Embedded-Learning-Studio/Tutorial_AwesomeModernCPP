#include <cstdio>

#include "calc.h"

int main() {
    std::printf("clamp %d %d\n", clamp(-3, 0, 10), clamp(15, 0, 10));
    std::printf("sum %d\n", sum_range(1, 5));
    return 0;
}
