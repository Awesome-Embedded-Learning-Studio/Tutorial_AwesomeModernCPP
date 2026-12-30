// decltype(auto) 做返回类型，保留表达式的引用性
#include <cstdio>
#include <vector>

std::vector<int> g{1, 2, 3};

auto get_auto(size_t i) {
    return g[i];
} // auto 返回:int 的拷贝
decltype(auto) get_decltype(size_t i) {
    return g[i];
} // decltype(auto) 返回:int&，引用

int main() {
    get_decltype(0) = 100;  // 改的是 g[0]
    int copy = get_auto(1); // 拷贝出来
    copy = 200;             // 改的是拷贝，g[1] 不变
    // get_auto(1) = 200;               // 编不过:lvalue required as left operand of assignment
    std::printf("g = {%d, %d, %d}, copy=%d\n", g[0], g[1], g[2], copy);
    return 0;
}
