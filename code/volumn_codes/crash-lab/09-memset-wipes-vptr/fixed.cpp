// 崩溃实验室 12 的修法
//
// 想要一个「归零」的对象,就让类型自己说清楚归零是什么意思:给成员一个默认值,
// 用赋值或者重新构造,不走 memset。多态对象的头 8 个字节从来不是给用户铺的。

#include <cstdio>
#include <new>

struct Widget {
    virtual void draw() { std::printf("Widget::draw\n"); }
    virtual ~Widget() = default;
};

struct Button : Widget {
    int width = 80;
    void draw() override { std::printf("Button::draw width=%d\n", width); }

    void reset() { width = 80; } // 成员归零,虚表指针不碰
};

int main() {
    Button b;
    b.width = 300;
    b.draw();

    b.reset();
    b.draw();

    // 要是整个对象都想要一份新的,重新构造一个,旧的交给析构
    b.~Button();
    new (&b) Button;
    b.draw();

    std::printf("survived\n");
    return 0;
}
