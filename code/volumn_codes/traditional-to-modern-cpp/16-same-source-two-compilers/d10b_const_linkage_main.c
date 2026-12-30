#include <stdio.h>
const int kLimit = 100; // 再定义一次同名 const 全局变量
int main(void) {
    printf("kLimit = %d\n", kLimit);
    return 0;
}
