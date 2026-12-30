#include "parse.h"
#include <cstdio>

int main() {
    if (auto v = parse_int("42"))
        std::printf("1: ok %d\n", *v);
    if (!parse_int("x"))
        std::printf("2: failed\n");
    return 0;
}
