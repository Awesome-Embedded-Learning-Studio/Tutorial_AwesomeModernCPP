// C++ 实现:同样的两个函数、一个全局变量，再加重载和命名空间
int g_counter = 0;

int add(int a, int b) {
    return a + b;
}
int multiply(int a, int b) {
    return a * b;
}

int add(int a, int b, int c) {
    return a + b + c;
} // 重载
double add(double a, double b) {
    return a + b;
} // 重载

namespace util {
int helper(int x) {
    return x * 2;
}
} // namespace util
