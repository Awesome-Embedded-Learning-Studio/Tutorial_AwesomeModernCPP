// 结构体标签:C 里每次都要写 struct,C++ 里标签本身就是类型名
struct Point {
    int x;
    int y;
};
struct Point origin(void) {
    Point p = {0, 0};
    return p;
}
