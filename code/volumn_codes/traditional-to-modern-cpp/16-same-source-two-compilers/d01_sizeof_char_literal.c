// 两边都能编译，运行结果不同:C 里字符字面量是 int，C++ 里是 char
#include <stdio.h>
int main(void) {
    printf("sizeof('a') = %zu\n", sizeof('a'));
    return 0;
}
