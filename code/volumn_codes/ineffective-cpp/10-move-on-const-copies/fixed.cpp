// Ineffective C++ 05 的修法
//
// 别对 const 对象调 std::move。对象是 const 的，说明咱们承诺了它不会被改，那就别想移动它。
// 真需要移动，源对象就不该是 const。
// 看见 const T&& 推出来的 std::move，删掉 move，老老实实复制，或者把源对象的 const 去掉。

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
    Widget d = c; // 不 move，直接复制，意图清楚
    std::printf("const:     copy=%d move=%d\n", copy, move);
    return 0;
}
