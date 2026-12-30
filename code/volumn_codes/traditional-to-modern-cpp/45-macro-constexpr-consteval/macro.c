#include <stdio.h>
#define N 10
int main(void) {
    unsigned char buf[N];
    printf("macro=%zu\n", sizeof buf);
}
