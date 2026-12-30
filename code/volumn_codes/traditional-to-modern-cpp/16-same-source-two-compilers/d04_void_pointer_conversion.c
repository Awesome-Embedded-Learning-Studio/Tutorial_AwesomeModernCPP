// void* 转成具体类型指针:C 里隐式转换,C++ 里要显式转换
#include <stdlib.h>
int* make(void) {
    int* p = malloc(4 * sizeof(int));
    return p;
}
