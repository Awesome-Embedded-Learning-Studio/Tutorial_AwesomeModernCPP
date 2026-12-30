// 整数直接赋给枚举:C 里允许(有警告),C++ 里不允许
enum Color { RED, GREEN };
enum Color pick(void) {
    enum Color c = 1;
    return c;
}
