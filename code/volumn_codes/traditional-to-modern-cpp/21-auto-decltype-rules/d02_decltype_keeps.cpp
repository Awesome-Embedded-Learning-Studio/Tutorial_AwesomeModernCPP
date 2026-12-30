// decltype 看声明符，保留引用、保留 const
#include <cstdio>
#include <type_traits>

int main() {
    int x = 1;
    const int cx = 2;
    const int& crx = cx;

    decltype(cx) d1 = 0;      // cx 声明是 const int，d1 是 const int
    decltype(crx) d2 = x;     // crx 声明是 const int&，d2 是 const int&
    decltype((cx)) d3 = cx;   // (cx) 是带括号的表达式，左值，推成 const int&
    decltype(auto) d4 = (cx); // C++14，用 decltype 规则推 auto，const int&

    static_assert(std::is_same_v<decltype(d1), const int>);
    static_assert(std::is_same_v<decltype(d2), const int&>);
    static_assert(std::is_same_v<decltype(d3), const int&>);
    static_assert(std::is_same_v<decltype(d4), const int&>);
    std::puts("decltype: keeps ref and const; (expr) is lvalue so it's a reference");
    return 0;
}
