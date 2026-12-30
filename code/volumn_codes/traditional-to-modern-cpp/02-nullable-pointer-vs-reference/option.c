#include <stdio.h>

static int f(int* p) {
    if (!p)
        return -1;
    return ++*p;
}

int main(void) {
    int n = 41;
    printf("C: value=%d absent=%d\n", f(&n), f(NULL));
}
