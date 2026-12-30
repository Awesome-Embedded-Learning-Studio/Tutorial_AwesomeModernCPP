// 生存期错误:在原始内存上直接用对象，没构造;析构之后再用
#include <cstdio>
#include <new>

struct Counted {
    int value;
    Counted() : value(42) {}
    ~Counted() { value = -1; }
};

int main() {
    alignas(Counted) unsigned char buffer[sizeof(Counted)];
    Counted* p = reinterpret_cast<Counted*>(buffer); // 还没有对象，只是指针
    // std::printf("%d\n", p->value);                  // UB:对象还没构造
    new (p) Counted(); // 构造
    std::printf("after construct: %d\n", p->value);
    p->~Counted(); // 析构，value 被改成 -1
    std::printf("after destruct: %d (reading a dead object is UB)\n", p->value);
    return 0;
}
