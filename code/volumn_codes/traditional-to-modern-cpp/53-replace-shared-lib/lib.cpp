#include "api.h"
#include <cstdio>
void fill(Pair* p) {
    std::fprintf(stderr, "library=%zu\n", sizeof *p);
#ifdef WIDE
    p->tag = 0;
#endif
    p->a = 7;
    p->b = 5;
}
#ifdef EXTRA
extern "C" int extra() {
    return 42;
}
#endif
