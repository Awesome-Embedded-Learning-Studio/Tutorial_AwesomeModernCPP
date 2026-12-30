// C++ 版:成员函数,编译器自动传 this
struct Point {
    int x;
    int y;
    int get_x() const { return x; }
    void set_x(int v) { x = v; }
    __attribute__((noinline)) int sum(int add) const { return x + y + add; }
};

int main() {
    Point p{1, 2};
    p.set_x(10);
    return p.sum(p.get_x());
}
