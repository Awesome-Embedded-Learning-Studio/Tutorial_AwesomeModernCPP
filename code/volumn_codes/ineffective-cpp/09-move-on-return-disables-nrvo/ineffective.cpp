// Ineffective C++ 04 - 给返回值加了 std::move，反而多了一次移动构造
//
// 写这段代码的人学过「返回大对象要 std::move」，于是 return std::move(w)。
// 可 C++ 标准早就规定了返回局部变量时可以直接在调用者的位置构造(NRVO)，
// 不加 move 是零复制零移动，加了 move 反而把 NRVO 禁掉了，必须走一次移动构造。
// 这里用的是 string 成员，移动便宜。要是成员是数组或者移动本身就贵的类型，多出来的这一次就真的疼。
//
// 两家编译器都会警告:-Wpessimizing-move，g++ 和 clang++ 都报，-Wall 就有。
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

Widget make_plain() {
    Widget w;
    w.tag = "hello";
    return w; // NRVO：w 直接构造在返回槽上，0 复制 0 移动
}

Widget make_moved() {
    Widget w;
    w.tag = "hello";
    return std::move(w); // 禁用 NRVO，多一次移动构造
}

int main() {
    Widget a = make_plain();
    std::printf("plain: ctor=%d copy=%d move=%d\n", ctor, copy, move);
    ctor = copy = move = 0;
    Widget b = make_moved();
    std::printf("moved: ctor=%d copy=%d move=%d\n", ctor, copy, move);
    return 0;
}
