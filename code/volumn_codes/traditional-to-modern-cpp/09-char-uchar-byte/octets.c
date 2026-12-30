#include <stdio.h>

int main(void) {
    char c = 0x41;
    unsigned char u = 0x41;
    printf("char: %c plus=%d shift=%d less=%d\n", c, c + 1, c << 1, c < 0x42);
    printf("unsigned char: %c plus=%d shift=%d less=%d\n", u, u + 1, u << 1, u < 0x42);
}
