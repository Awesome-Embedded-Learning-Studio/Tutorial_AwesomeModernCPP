// 11 - 严格别名:同一块内存，一会儿当 int 访问，一会儿当 float 访问
//
// 崩溃诱因:这一案不崩。它错在编译器可以假设一个 int 对象不会被一个 float 左值改动，
// 于是把 *i 的读取优化成上一次写入的常量。-O0 下结果碰巧对，-O2 下结果就变了。
//
// 三份可执行文件来自同一份源码:
//   ./crash             -O0
//   ./crash_o2          -O2
//   ./crash_o2_noalias  -O2 -fno-strict-aliasing

#include <cstdio>
#include <cstring>

// i 和 f 在调用方指向同一块内存。编译器有权假设 *f = 0.0f 不会改动 *i。
int check(int* i, float* f) {
    *i = 1;
    *f = 0.0f; // 把 int 的四个字节整体写成了 0
    return *i; // 按 char 字节看，这里读到的应该是 0；编译器却可以直接返回 1
}

// 第二个场景:把一个 int 的地址强转成 float* 再写回去
int through_cast() {
    int x = 1;
    float* fp = reinterpret_cast<float*>(&x);
    *fp = 0.0f;
    return x; // 按字节看是 0，优化后可能还是 1
}

// 对照:用 char 指针看同一块内存是标准允许的，char 可以给任何对象起别名
int through_char() {
    int x = 1;
    char* cp = reinterpret_cast<char*>(&x);
    for (int k = 0; k < 4; ++k)
        cp[k] = 0;
    return x; // 一定是 0，这条通道是合法的
}

int main() {
    std::printf("check:          ");
    int as_int = 0;
    float* as_float = reinterpret_cast<float*>(&as_int);
    std::printf("%d\n", check(&as_int, as_float));

    std::printf("through_cast:   %d\n", through_cast());
    std::printf("through_char:   %d\n", through_char());
    return 0;
}
