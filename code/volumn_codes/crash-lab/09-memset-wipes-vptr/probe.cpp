// 崩溃实验室 12 的对照实验:同一个 memset,g++ 和 clang++ 在 -O2 下读不读虚表
//
// ./probe local    局部对象,局部指针
// ./probe global   全局对象,局部指针
// ./probe arg      指针穿过不内联函数
// ./probe runtime  运行期才知道动态类型
//
// g++ -O2:  local 和 global 不读虚表,arg 和 runtime 读
// clang++ -O2:  四种都读

#include <cstdio>
#include <cstring>

struct Widget {
    virtual void draw() { std::printf("Widget::draw\n"); }
    virtual ~Widget() = default;
};
struct Button : Widget {
    void draw() override { std::printf("Button::draw\n"); }
};
struct Slider : Widget {
    void draw() override { std::printf("Slider::draw\n"); }
};

#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((noinline))
#endif
void scrub(void* p, unsigned long n) {
    std::memset(p, 0, n);
}

#if defined(_MSC_VER)
__declspec(noinline)
#else
__attribute__((noinline))
#endif
void draw_via(Widget* p) {
    p->draw();
}

Button g_button;

int main(int argc, char** argv) {
    const char* mode = argc > 1 ? argv[1] : "local";
    if (std::strcmp(mode, "local") == 0) {
        Button b;
        scrub(&b, sizeof b);
        Widget* p = &b;
        p->draw();
    } else if (std::strcmp(mode, "global") == 0) {
        scrub(&g_button, sizeof g_button);
        Widget* p = &g_button;
        p->draw();
    } else if (std::strcmp(mode, "arg") == 0) {
        Button b;
        scrub(&b, sizeof b);
        draw_via(&b);
    } else if (std::strcmp(mode, "runtime") == 0) {
        Button b;
        scrub(&b, sizeof b);
        Widget* q = argc > 100 ? static_cast<Widget*>(new Slider) : &b;
        q->draw();
    }
    std::printf("%s: survived\n", mode);
    return 0;
}
