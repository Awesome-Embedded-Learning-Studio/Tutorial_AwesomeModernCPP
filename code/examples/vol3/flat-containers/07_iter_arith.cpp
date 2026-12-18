// 07-flat-map-vs-map-differences 的示例：迭代器随机访问并就地改值

#include <flat_map>
#include <print>
#include <string>

int main() {
    std::flat_map<int, std::string> m{{1, "a"}, {2, "b"}, {3, "c"}};
    auto it = m.begin();
    std::println("*(it+2)=({},{})", (it + 2)->first, (it + 2)->second);
    it += 1;
    it->second = "B";
    for (auto&& [k, v] : m) {
        std::print("({},{}) ", k, v);
    }
    std::println("");
}
