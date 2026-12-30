// 崩溃实验室 12 - memset 把虚表指针抹成 0
//
// 写这段代码的人想把对象「归零」,顺手拿 memset 对整个对象铺了一遍 0。
// 多态对象的头 8 个字节是虚表指针,一起被抹掉了。之后经指针或引用调虚函数,
// 程序去地址 0 处找函数,段错误。
//
// 编译器在这一案里站在两边:g++ -O2 看穿了局部对象的动态类型,直接去虚化,
// 根本不读虚表,退出码 0;clang++ -O2 老老实实读虚表,读到 0,退出码 139。
// 把指针穿过一个不内联的函数,g++ 也就只能读虚表了。

#include <cstdio>
#include <cstring>

struct Widget {
    virtual void draw() { std::printf("Widget::draw\n"); }
    virtual ~Widget() = default;
};

struct Button : Widget {
    int width = 80;
    void draw() override { std::printf("Button::draw width=%d\n", width); }
};

// 不内联,让编译器看不见里面的 memset,也没法把它和调用点拼起来优化
#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((noinline))
#endif
void reset_bytes(void* p, unsigned long n) {
    std::memset(p, 0, n);
}

int main() {
    Button b;
    b.draw();

    reset_bytes(&b, sizeof b);

    // 想把对象归零后再画一次。虚表指针已经是 0 了。
    Widget* p = &b;
    std::printf("about to draw through pointer, vptr=%p\n", *reinterpret_cast<void**>(p));
    p->draw();
    std::printf("survived\n");
    return 0;
}
