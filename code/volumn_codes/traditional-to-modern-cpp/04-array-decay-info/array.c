#include <stdio.h>

static void f(int a[]) {
    printf("C parameter: bytes=%zu\n", sizeof a);
}

int main(void) {
    int a[5] = {1, 2, 3, 4, 5};
    printf("C caller: bytes=%zu element=%zu\n", sizeof a, sizeof a[0]);
    f(a);
}
