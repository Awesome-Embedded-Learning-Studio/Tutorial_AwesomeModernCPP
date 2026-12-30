// Ineffective C++ 04 的修法
//
// 把 return std::move(w) 改回 return w，让 NRVO 生效。
// 返回局部变量时别加 move，编译器会做复制消除，加了反而禁用它。
// 返回函数参数也不用加：C++17 起按名字返回参数本身就走隐式移动，加了会被 -Wredundant-move 警告。
// 真正要加 move 的是返回成员或者全局对象，那时候按名字返回是复制。

#include <cstdio>
#include <string>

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
    return w; // 不加 move，NRVO 生效
}

Widget make_also_plain() {
    Widget w;
    w.tag = "hello";
    return w; // 同样不加 move
}

int main() {
    Widget a = make_plain();
    std::printf("plain: ctor=%d copy=%d move=%d\n", ctor, copy, move);
    ctor = copy = move = 0;
    Widget b = make_also_plain();
    std::printf("also plain: ctor=%d copy=%d move=%d\n", ctor, copy, move);
    return 0;
}
