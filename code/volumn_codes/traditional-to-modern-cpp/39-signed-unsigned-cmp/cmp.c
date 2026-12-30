#include <limits.h>
#include <stdio.h>
static void compare(int x, unsigned y) {
    printf("%d %u as_unsigned=%u raw=%d fixed=%d\n", x, y, (unsigned)x, x < y,
           x < 0 || (unsigned)x < y);
}
int main(void) {
    compare(-1, 1u);
    compare(-1, UINT_MAX);
    compare(0, 0u);
    compare(INT_MAX, UINT_MAX);
}
