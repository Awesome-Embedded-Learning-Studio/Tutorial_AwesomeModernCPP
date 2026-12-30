// auto 从表达式推导，丢引用、丢顶层 const
#include <cstdio>
#include <type_traits>

int main() {
    const int cx = 2;
    const int& crx = cx;

    auto a1 = cx;   // 表达式是 const int 的 prvalue，auto 推成 int，丢 const
    auto a2 = crx;  // 表达式是 const int& 的 lvalue，auto 丢引用再丢 const，推成 int
    auto& a3 = crx; // auto& 保留引用，const 是底层的，保留，推成 const int&
    auto* a4 = &cx; // &cx 是 const int*，推成 const int*

    static_assert(std::is_same_v<decltype(a1), int>);
    static_assert(std::is_same_v<decltype(a2), int>);
    static_assert(std::is_same_v<decltype(a3), const int&>);
    static_assert(std::is_same_v<decltype(a4), const int*>);
    std::puts("auto: strips ref and top-level const; auto& / auto* keep them");
    return 0;
}
