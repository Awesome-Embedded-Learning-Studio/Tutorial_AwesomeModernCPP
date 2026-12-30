#include "widget.h"
Widget::Widget(int a, int b) : tag_(0x1234), a_(a), b_(b) {}
int Widget::a() const {
    return a_;
}
int Widget::b() const {
    return b_;
}
int Widget::sum() const {
    return a_ + b_;
}
