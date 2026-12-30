#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#define IS_INT(x) _Generic((x), int: 1, default: 0)
int main(void) {
    int8_t a = 120;
    uint8_t u = 200;
    printf("width=%zu,%zu signed=%d\n", sizeof a, sizeof(a + 1), CHAR_MIN < 0);
    printf("sum=%d int=%d product=%d int=%d\n", a + a, IS_INT(a + a), u * u, IS_INT(u * u));
}
