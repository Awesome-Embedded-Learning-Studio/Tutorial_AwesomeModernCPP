#include <stdio.h>
int main(void) {
    int i = 1;
    int value = (i++, i++);
    printf("comma=%d i=%d\n", value, i);
}
