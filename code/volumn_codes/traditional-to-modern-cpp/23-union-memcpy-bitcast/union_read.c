/* 联合体:写一个成员读另一个成员,C 里是实现定义,C++ 里是未定义行为(在 C++ 里不这么写) */
#include <stdio.h>

union FloatBits {
    float f;
    unsigned int u;
};

int main(void) {
    union FloatBits fb;
    fb.f = 1.0f;
    printf("float 1.0f bits = 0x%x\n", fb.u); /* C: 实现定义，GCC 文档说了按位读 */
    return 0;
}
