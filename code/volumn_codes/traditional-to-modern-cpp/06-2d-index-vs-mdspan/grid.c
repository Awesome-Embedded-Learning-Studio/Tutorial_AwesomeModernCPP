#include <stdio.h>

static int cell(const int* p, size_t i, size_t j) {
    return p[i * 4 + j];
}

int main(void) {
    int a[16];
    for (int k = 0; k < 16; ++k)
        a[k] = k;
    printf("C: (1,3)=%d (3,1)=%d diagonal=%d\n", cell(a, 1, 3), cell(a, 3, 1), cell(a, 2, 2));
}
