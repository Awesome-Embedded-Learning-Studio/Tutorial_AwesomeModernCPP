#include <stdio.h>
int main(void) {
    int x = 5;
    int *a = &x, b = 9;
    printf("*a=%d b=%d sizes=%zu,%zu\n", *a, b, sizeof a, sizeof b);
}
