// 05-four-flat-containers-usage 的示例：用初始化列表、from_range 和 sorted_unique 构造三个容器

#include <flat_map>
#include <flat_set>
#include <print>
#include <string>
#include <vector>

int main() {
    std::vector<int> keys{1, 2, 3};
    std::vector<std::string> values{"one", "two", "three"};
    std::flat_map<int, std::string> m(std::sorted_unique, keys, values);

    std::vector<int> dup{3, 1, 2, 3, 1};
    std::flat_set<int> unique_set(std::from_range, dup);
    std::flat_multiset<int> multi_set(std::from_range, dup);

    for (auto const& [k, v] : m)
        std::print("({},{}) ", k, v);
    std::println();
    for (int x : unique_set)
        std::print("{} ", x);
    std::println("size={}", unique_set.size());
    for (int x : multi_set)
        std::print("{} ", x);
    std::println("size={}", multi_set.size());
    return 0;
}
