// C++ 版本:同一个功能,再加上重载、命名空间、extern "C" 和模板
int add(int a, int b) {
    return a + b;
}
double add(double a, double b) {
    return a + b;
}
namespace calc {
int add(int a, int b) {
    return a + b;
}
} // namespace calc
extern "C" int c_add(int a, int b) {
    return a + b;
}
template <class T> T twice(T v) {
    return v + v;
}
int use_all() {
    return add(1, 2) + add(1.5, 2.5) + calc::add(1, 2) + c_add(1, 2) + twice(3);
}
