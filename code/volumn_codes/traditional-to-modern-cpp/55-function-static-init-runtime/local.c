#include <stdio.h>
static int* get(void) {
    static int x = 7;
    return &x;
}
int main(void) {
    puts("enter");
    int* a = get();
    int* b = get();
    printf("same=%d value=%d\n", a == b, *b);
}
