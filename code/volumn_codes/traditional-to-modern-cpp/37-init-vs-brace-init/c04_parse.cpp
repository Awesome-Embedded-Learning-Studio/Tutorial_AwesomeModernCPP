#include <cstdio>
#include <type_traits>
struct Widget {
    int value = 7;
};
int main() {
    Widget w();
    static_assert(std::is_function<decltype(w)>::value, "function");
    Widget obj{};
    std::printf("function=%d value=%d\n", std::is_function<decltype(w)>::value, obj.value);
}
