#include "api.h"
#include <stdio.h>
int main(void) {
    struct Pair p;
    fprintf(stderr, "caller=%zu\n", sizeof p);
    fill(&p);
    printf("sum=%d\n", p.a + p.b);
    return p.a + p.b != 12;
}
