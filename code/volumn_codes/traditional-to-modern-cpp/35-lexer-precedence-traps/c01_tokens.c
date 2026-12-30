#include <stdio.h>

int main(void) {
    int a = 2, b = 7, i = 4, x = 12, divisor = 3;
    int* p = &divisor;
    int sum = a++ + b;
    int neg = - -i;
    printf("sum=%d a=%d b=%d neg=%d i=%d quotient=%d\n", sum, a, b, neg, i, x / *p);
    a = b // c
        ;
    printf("assigned=%d\n", a);
}
