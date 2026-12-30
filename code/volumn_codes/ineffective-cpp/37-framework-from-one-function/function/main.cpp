#include "parse.h"
#include <cstdio>

int main() {
    auto v = parse_csv("a,b,c");
    std::printf("%zu\n", v.size());
    return v.size() == 3 ? 0 : 1;
}
