// C++ 实现:真身是个类，布局可以随便改，C 接口不动
#include "widget_c.h"
#include <new>

struct Widget {
    int tag = 0x1234; // v2 加的,调用方不知道
    int a;
    int b;
    int extra[4] = {}; // v3 加的,调用方还是不知道
};

extern "C" {

Widget* widget_create(int a, int b) {
    return new (std::nothrow) Widget{0x1234, a, b};
}

void widget_destroy(Widget* w) {
    delete w; // delete NULL 是 no-op
}

int widget_a(const Widget* w) {
    return w ? w->a : 0;
}

int widget_get(const Widget* w, int key, int* out) {
    if (!w)
        return -1;
    if (key < 0 || key >= 4)
        return -2;
    *out = w->extra[key];
    return 0;
}
}
