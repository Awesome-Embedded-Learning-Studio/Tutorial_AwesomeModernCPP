#include <limits.h>
#include <stdio.h>
int main(int argc, char** argv) {
    (void)argv;
    volatile int top = INT_MAX;
    volatile unsigned cap = UINT_MAX;
    if (argc > 1) {
        printf("signed=%d\n", top + 1);
        return 0;
    }
    long input = (long)top + 1L;
    int small = input;
    printf("wrap=%u input=%ld small=%d\n", cap + 1u, input, small);
}
