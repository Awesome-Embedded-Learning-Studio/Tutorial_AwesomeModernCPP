// 崩溃实验室 13 - 全局对象的初始化顺序
//
// 这个翻译单元里有一个全局对象 g_first，它的初值要从另一个翻译单元的
// g_table 里取。两个 .o 在链接命令里谁排前面，谁的动态初始化就先跑。
// 排前面的若是这一份，g_table 还没构造，front() 就在 .init_array 阶段断言崩溃，
// main 一行都没执行。
//
// 分别构建:
//   g++ -std=c++17 -O0 -g first_user.cpp table.cpp -o order_a   # 这份在前,崩
//   g++ -std=c++17 -O0 -g table.cpp first_user.cpp -o order_b   # 这份在后,活

#include <cstdio>
#include <vector>

extern std::vector<int> g_table;

int g_first = g_table.front(); // 依赖另一个翻译单元的全局对象

int main() {
    std::printf("g_first=%d\n", g_first);
    return 0;
}
