// 05-four-flat-containers-usage 的示例：insert_range 给四个容器批量灌数据

#include <flat_map>
#include <flat_set>
#include <print>
#include <vector>

int main() {
    std::vector<std::pair<int, int>> batch{{1, 10}, {3, 30}, {2, 20}};
    std::flat_map<int, int> m;
    m.insert_range(batch);
    for (auto const& [k, v] : m)
        std::print("({},{}) ", k, v);
    std::println();

    std::flat_set<int> s{1, 3, 5};
    s.insert_range(std::vector<int>{4, 2, 3});
    for (int x : s)
        std::print("{} ", x);
    std::println("size={}", s.size());

    std::flat_multiset<int> ms{1, 3, 5};
    ms.insert_range(std::vector<int>{4, 2, 3});
    for (int x : ms)
        std::print("{} ", x);
    std::println("size={}", ms.size());

    std::vector<std::pair<int, int>> sorted{{4, 40}, {6, 60}};
    m.insert_range(std::sorted_unique, sorted);
    for (auto const& [k, v] : m)
        std::print("({},{}) ", k, v);
    std::println();
    return 0;
}
