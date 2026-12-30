// C++ 对象表示:同样的成员,加虚函数、加继承、加 alignas
#include <cstddef>
#include <cstdio>

struct Plain {
    char c;
    int i;
    char d;
}; // 和 C 的 struct A 一样
struct WithVirtual {
    char c;
    virtual void f();
    int i;
    char d;
}; // 多一个 vptr
struct Empty {};
struct WithAlignas {
    char c;
    alignas(64) int i;
}; // 对齐到缓存行

void WithVirtual::f() {}

int main() {
    std::printf("Plain:        size=%zu align=%zu\n", sizeof(Plain), alignof(Plain));
    // WithVirtual 有虚函数，不是标准布局类型，offsetof 在它上面是「条件支持」的，编译器会警告
    // 这个警告本身就是本案的一个点:C++ 对象布局不像 C 结构体那样有标准保证
    std::printf("WithVirtual:  size=%zu align=%zu c@%zu i@%zu\n", sizeof(WithVirtual),
                alignof(WithVirtual), offsetof(WithVirtual, c), offsetof(WithVirtual, i));
    std::printf("Empty:        size=%zu align=%zu\n", sizeof(Empty), alignof(Empty));
    std::printf("WithAlignas:  size=%zu align=%zu i@%zu\n", sizeof(WithAlignas),
                alignof(WithAlignas), offsetof(WithAlignas, i));
    return 0;
}
