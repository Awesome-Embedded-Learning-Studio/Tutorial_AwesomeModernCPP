#include <cstdio>
struct Foo {
    int value;
    Foo() : value(7) { std::puts("Foo()"); }
};
Foo& get() {
    static Foo x;
    return x;
}
int main() {
    std::puts("enter");
    Foo& a = get();
    Foo& b = get();
    std::printf("same=%d value=%d\n", &a == &b, b.value);
}
