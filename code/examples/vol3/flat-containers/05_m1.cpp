// 05-four-flat-containers-usage 的示例：multi 版本上找齐、数清、删光等价键

#include <flat_map>
#include <flat_set>
#include <iterator>
#include <print>
#include <string>

int main() {
    std::flat_multimap<std::string, int> mm;
    mm.insert({"b", 1});
    mm.insert({"a", 2});
    mm.insert({"d", 6});
    mm.insert({"b", 3});
    mm.insert({"a", 4});
    mm.insert({"c", 5});
    mm.insert({"d", 7});
    for (auto const& [k, v] : mm)
        std::print("({},{}) ", k, v);
    std::println();

    auto [lo, hi] = mm.equal_range("b");
    std::print("equal_range(b): ");
    for (auto it = lo; it != hi; ++it)
        std::print("({},{}) ", it->first, it->second);
    std::println("count={}", std::distance(lo, hi));
    std::println("count(a)={} count(z)={}", mm.count("a"), mm.count("z"));
    std::println("erase(a) 返回 {}", mm.erase("a"));
    for (auto const& [k, v] : mm)
        std::print("({},{}) ", k, v);
    std::println();
    std::println("find(b)->second={}", mm.find("b")->second);

    std::flat_multiset<int> ms{3, 1, 3, 2, 3};
    auto [lo2, hi2] = ms.equal_range(3);
    std::print("multiset equal_range(3): ");
    for (auto it = lo2; it != hi2; ++it)
        std::print("{} ", *it);
    std::println("count={}", ms.count(3));
    std::println("lower_bound(2)={} upper_bound(3)==end: {}", *ms.lower_bound(2),
                 ms.upper_bound(3) == ms.end());
    return 0;
}
