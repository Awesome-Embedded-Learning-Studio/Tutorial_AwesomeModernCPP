// 05-four-flat-containers-usage 的示例：带重复键的数据灌进两个标签版本

#include <flat_set>
#include <print>
#include <vector>

int main() {
    std::flat_set<int> s(std::sorted_unique, std::vector<int>{1, 1, 2});
    std::print("flat_set 里: ");
    for (int x : s)
        std::print("{} ", x);
    std::println("size={} count(1)={}", s.size(), s.count(1));
    std::flat_multiset<int> ms(std::sorted_equivalent, std::vector<int>{1, 1, 2});
    std::print("flat_multiset 里: ");
    for (int x : ms)
        std::print("{} ", x);
    std::println("size={} count(1)={}", ms.size(), ms.count(1));
    return 0;
}
