#include <stdio.h>

static int f(int* p, size_t n) {
    int sum = 0;
    for (size_t i = 0; i < n; ++i)
        sum += p[i];
    return sum;
}

int main(void) {
    int a[] = {1, 2, 3, 4, 5};
    printf("C: empty=%d middle=%d all=%d\n", f(NULL, 0), f(a + 1, 3), f(a, 5));
}
