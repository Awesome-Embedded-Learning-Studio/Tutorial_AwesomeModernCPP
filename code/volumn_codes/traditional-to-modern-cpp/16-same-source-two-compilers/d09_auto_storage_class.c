// auto 在 C 里是存储类说明符(可省略的冗余写法),在 C++ 里是类型推导
int old(void) {
    auto int x = 1;
    return x;
}
