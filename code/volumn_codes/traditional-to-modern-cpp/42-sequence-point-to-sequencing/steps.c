#include <stdio.h>
int main(void) {
    int i = 1;
    int a[] = {9, 9, 9};
#ifdef DIRECT
    i = i++;
#else
    int old = i++;
    i = old;
#endif
    printf("self=%d\n", i);
    i = 1;
#ifdef DIRECT
    a[i] = i++;
#else
    old = i++;
    a[i] = old;
#endif
    printf("i=%d a=%d,%d,%d\n", i, a[0], a[1], a[2]);
}
