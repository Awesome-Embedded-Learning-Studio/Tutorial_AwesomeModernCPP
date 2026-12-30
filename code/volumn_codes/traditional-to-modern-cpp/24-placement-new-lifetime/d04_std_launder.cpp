// std::launder (C++17):在同一块内存上重新构造之后，旧指针不能再直接用，要 launder
#include <cstdio>
#include <new>

struct X {
    const int n;
};
int main() {
    X* p = new X{3}; // p->n 是 const int
    int a = p->n;
    new (p) X{5}; // 在同一块内存上重新构造，n 变成 5
    // int b = p->n;                     // UB:旧指针 p 指的是旧对象，编译器可能缓存了 3
    int b = std::launder(p)->n; // launder 告诉编译器「这是个新对象」
    std::printf("a=%d b=%d\n", a, b);
    return 0;
}
