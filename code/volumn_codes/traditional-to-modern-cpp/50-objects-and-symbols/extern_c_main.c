#include <stdio.h>
/* C 这边的调用方:它只认识 c_add 这个没有修饰的名字 */
extern int c_add(int, int);
extern int caller(void);
int main(void) {
    printf("c_add(1,2) = %d, caller() = %d\n", c_add(1, 2), caller());
    return 0;
}
