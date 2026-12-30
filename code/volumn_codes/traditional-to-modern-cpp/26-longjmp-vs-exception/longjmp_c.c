/* C 版:没有析构函数，longjmp 是合法的控制流 */
#include <setjmp.h>
#include <stdio.h>

jmp_buf buf;

void inner(void) {
    puts("  in inner, about to longjmp");
    longjmp(buf, 1);
}

int main(void) {
    if (setjmp(buf) == 0) {
        inner();
        puts("  never printed");
    } else {
        puts("  back in main after longjmp");
    }
    puts("  main continues");
    return 0;
}
