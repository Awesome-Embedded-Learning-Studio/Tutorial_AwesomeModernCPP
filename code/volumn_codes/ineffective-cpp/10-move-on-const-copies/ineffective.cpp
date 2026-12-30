// Ineffective C++ 05 - 对 const 对象调 std::move，走的是复制构造
//
// 写这段代码的人学过「返回前 std::move 一下能省复制」，于是对什么都 move。
// 可 std::move 不移动任何东西，它只是把表达式转成右值引用。
// 对 const 对象调 std::move，推出来的是 const W&&，移动构造的参数是 W&&，const 进不去，
// 重载决议只能选复制构造。move 写了，复制照走。
// 两家编译器都不警告：这个 move 对一个 const 局部变量来说是「多余的」，可 -Wall -Wextra 下
// g++ 和 clang++ 都没报，-O0 -O2 都没报。编译器拦不住这一种，得自己看。
//
// 用法: ./ineffective

#include <cstdio>
#include <string>
#include <utility>

int ctor = 0, copy = 0, move = 0;

struct Widget {
    std::string tag;
    Widget() { ++ctor; }
    Widget(const Widget& o) : tag(o.tag) { ++copy; }
    Widget(Widget&& o) noexcept : tag(std::move(o.tag)) { ++move; }
};

int main() {
    Widget a;
    ctor = copy = move = 0;
    Widget b = std::move(a);
    std::printf("non-const: copy=%d move=%d\n", copy, move);

    const Widget c;
    ctor = copy = move = 0;
    Widget d = std::move(c);
    std::printf("const:     copy=%d move=%d\n", copy, move);
    return 0;
}
