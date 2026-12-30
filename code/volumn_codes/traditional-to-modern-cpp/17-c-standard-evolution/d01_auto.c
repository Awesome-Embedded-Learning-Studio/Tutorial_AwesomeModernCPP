/* 点 1:auto 从存储类说明符变成类型推导
 *
 * gnu89: auto x = 42 是「auto int x = 42」，auto 是存储类；auto x = 42.0 警告降级成 int，不报错
 * c99:  auto 还是存储类，可隐式 int 不让了，error
 * c23:  auto 变成类型推导，auto x = 42 推成 int，和 C++ 一样
 */
int main(void) {
    auto x = 42;
    return x;
}
