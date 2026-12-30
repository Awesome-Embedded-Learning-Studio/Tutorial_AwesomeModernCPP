// 崩溃实验室 13 的对照组:被依赖的一方
//
// int g_base_value = 21 是常量初始化,编译期就把 21 写进 .data,
// 不需要跑构造函数,也就没有「还没构造完就被读」的窗口。

int g_base_value = 21;

int g_base() {
    return g_base_value * 2;
}
