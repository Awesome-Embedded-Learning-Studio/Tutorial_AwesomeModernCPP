// C++:虚函数,编译器生成 vtable 和 vptr
#include <cstdio>

struct Shape {
    virtual double area() const = 0;
    virtual const char* name() const = 0;
    virtual ~Shape() = default;
};

struct Circle : Shape {
    double r;
    explicit Circle(double r) : r(r) {}
    double area() const override { return 3.14159 * r * r; }
    const char* name() const override { return "circle"; }
};

struct Square : Shape {
    double side;
    explicit Square(double s) : side(s) {}
    double area() const override { return side * side; }
    const char* name() const override { return "square"; }
};

int main() {
    Circle c(2.0);
    Square q(3.0);
    Shape* shapes[] = {&c, &q};
    for (int i = 0; i < 2; ++i)
        std::printf("%s area=%.2f\n", shapes[i]->name(), shapes[i]->area());
    std::printf("sizeof Shape=%zu Circle=%zu\n", sizeof(Shape), sizeof(Circle));
    return 0;
}
