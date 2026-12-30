#include <stdio.h>
#ifdef _WIN32
__declspec(dllimport)
#endif
int add(int, int);
int main(void) {
    int sum = add(7, 5);
    printf("add(7,5)=%d\n", sum);
    return sum != 12;
}
