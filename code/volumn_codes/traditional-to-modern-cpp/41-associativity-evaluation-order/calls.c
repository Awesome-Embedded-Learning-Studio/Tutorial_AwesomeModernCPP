#include <stdio.h>
#ifdef __cplusplus
#    include <iostream>
#endif
static int f(void) {
    putchar('F');
    return 8;
}
static int g(void) {
    putchar('G');
    return 3;
}
static int h(void) {
    putchar('H');
    return 2;
}
static void pair(int a, int b) {
    printf(" pair=%d,%d\n", a, b);
}
int main(void) {
    int sum = f() + g();
    printf(" sum=%d\n", sum);
    int d = f() - g() - h();
    printf(" diff=%d\n", d);
    pair(f(), g());
#ifdef __cplusplus
    std::cout << f() << g() << '\n';
#endif
}
