#include "parse.h"
#include <cstdio>

int main() {
    Parser p;
    auto v = p.parse("a,b,c");
    std::printf("%zu\n", v.size());
    return v.size() == 3 ? 0 : 1;
}
