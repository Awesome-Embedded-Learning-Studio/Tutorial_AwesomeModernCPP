// 错误:绕过头文件，自己声明，没写 extern "C"，按 C++ 修饰名找
#include <cstdio>

int math_add(int a, int b); // 没有 extern "C"，编出来找 _Z8math_addii
extern int g_calls;

int main() {
    std::printf("%d\n", math_add(2, 3));
    return 0;
}
