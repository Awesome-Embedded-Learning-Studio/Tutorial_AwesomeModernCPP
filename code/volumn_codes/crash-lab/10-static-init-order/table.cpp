// 崩溃实验室 13 - 被依赖的全局对象
//
// std::vector 的构造是动态初始化，编译器把它登记进 .init_array，
// 由运行时在 main 之前按链接顺序逐个调用。常量初始化的 int x = 21; 不走这条路，
// 复现不了顺序问题，所以这里必须用容器或者 string 一类的类型。

#include <vector>

std::vector<int> g_table = {7, 8, 9};
