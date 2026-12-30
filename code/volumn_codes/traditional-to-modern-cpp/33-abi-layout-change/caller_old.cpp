// 调用方按 v1 的头文件编:sizeof(Widget) 是 8,a_ 在偏移 0
#include "widget.h"
#include <cstdio>
int main() {
    std::printf("sizeof(Widget)=%zu\n", sizeof(Widget));
    Widget w(10, 20);
    std::printf("a=%d b=%d sum=%d\n", w.a(), w.b(), w.sum());
    return 0;
}
