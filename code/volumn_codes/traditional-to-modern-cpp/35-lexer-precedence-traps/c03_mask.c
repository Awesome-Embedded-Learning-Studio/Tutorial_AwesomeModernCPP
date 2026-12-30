#include <stdio.h>

int main(void) {
    int flags = 4, mask = 4;
    printf("plain=%d grouped=%d\n", flags & mask == 4, (flags & mask) == 4);
}
