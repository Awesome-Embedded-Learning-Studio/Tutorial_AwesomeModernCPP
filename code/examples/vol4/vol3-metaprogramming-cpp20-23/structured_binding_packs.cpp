// 配套 10-structured-binding-packs.md「结构化绑定包与参数包索引」
// 编译运行:g++ -std=c++26 -Wall -Wextra structured_binding_packs.cpp -o sbp && ./sbp
// 需要的版本:GCC 16 / Clang 19 以上(P1061 结构化绑定包与 P2662 参数包索引)
#include <cstdio>
#include <functional>
#include <tuple>
#include <type_traits>
#include <utility>

// ---------- 结构化绑定包只能写在模板里 ----------
// 把下面这个函数的 template 那一行去掉,编译器会报
// "structured binding pack outside of template"
template <class... Ts>
void show(const std::tuple<int, Ts...>& t) {
    auto [head, ...rest] = t;   // head 拿走第一个 int,剩下的全收进 rest
    std::printf("head=%d  sizeof...(rest)=%zu", head, sizeof...(rest));
    if constexpr (sizeof...(rest) > 0) {   // 空包时不实例化这一行,越界是编译期错误
        std::printf("  rest...[0]=%d", rest...[0]);
    }
    std::printf("\n");
}

// ---------- 包可以不在末尾,也可以整个都是包 ----------
template <class... Ts>
void show_ends(const std::tuple<Ts...>& t) {
    auto [...init, last] = t;   // 包在前面,拿走最后一个元素
    std::printf("last=%d  sizeof...(init)=%zu\n", last, sizeof...(init));
}

template <class... Ts>
auto sum_all(const std::tuple<Ts...>& t) {
    auto [...all] = t;          // 没有具名元素,整包
    return (... + all);         // 一元左折叠
}

// ---------- 参数包索引:类型包和值包都能按编译期下标取 ----------
template <class... Ts>
using Head = Ts...[0];          // 类型包索引,得到一个类型

template <class... Ts>
constexpr auto first_of(Ts... args) {
    return args...[0];          // 函数参数包索引,得到一个值
}

// ---------- 实战:两个 tuple 的点积,不用 apply 也不用 index_sequence ----------
template <class P, class Q>
auto dot_product(P p, Q q) {
    auto&& [...p_elems] = p;
    auto&& [...q_elems] = q;
    return (... + (p_elems * q_elems));
}

// ---------- 实战:一个能吃 struct 的 apply ----------
// std::apply 到今天也只认 tuple-like 类型,下面这个对 struct 也能用
template <class F, class Tuple>
constexpr decltype(auto) my_apply(F&& f, Tuple&& t) {
    auto&& [...elems] = t;
    return std::invoke(std::forward<F>(f), elems...);
}

struct Point { int x; int y; int z; };
int calc(int a, int b, int c) { return a * 100 + b * 10 + c; }

int main() {
    std::puts("== 结构化绑定包 ==");
    show(std::tuple{1});
    show(std::tuple{1, 2});
    show(std::tuple{1, 2, 3, 4});

    std::puts("== 包在前面 / 整包 ==");
    show_ends(std::tuple{1, 2, 3});
    std::printf("sum_all=%d\n", sum_all(std::tuple{1, 2, 3, 4}));

    std::puts("== 参数包索引 ==");
    static_assert(std::is_same_v<Head<int, char, long>, int>);
    static_assert(first_of(7, 8, 9) == 7);
    std::printf("Head<int,char,long> 是 int:%d\n", std::is_same_v<Head<int, char, long>, int>);
    std::printf("first_of(7,8,9)=%d\n", first_of(7, 8, 9));

    std::puts("== dot_product / my_apply ==");
    std::printf("dot=%d\n", dot_product(std::tuple{1, 2, 3}, std::tuple{4, 5, 6}));
    std::printf("my_apply(calc, tuple)=%d\n", my_apply(calc, std::tuple{1, 2, 3}));
    std::printf("my_apply(calc, Point)=%d\n", my_apply(calc, Point{4, 5, 6}));
}
