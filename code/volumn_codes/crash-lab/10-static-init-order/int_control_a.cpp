// 崩溃实验室 13 的对照组:被依赖的全局是 int 而不是容器
//
// g_value = g_base() 也是动态初始化,也进 .init_array,
// 但它跑的时候 g_base_value 已经在 .data 里了(编译期写进去的 21),
// 不管链接顺序怎样都读得到 21,所以复现不了顺序问题。
//
// g++ -std=c++17 -O0 int_control_a.cpp int_control_b.cpp -o int_a
// g++ -std=c++17 -O0 int_control_b.cpp int_control_a.cpp -o int_b
// 两种顺序都是 g_value=42

#include <cstdio>

extern int g_base();

int g_value = g_base();

int main() {
    std::printf("g_value=%d\n", g_value);
    return 0;
}
