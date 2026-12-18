// 07-flat-map-vs-map-differences 的示例：extract 掏出底层容器，replace 装回去

#include <flat_map>
#include <print>
#include <string>

int main() {
    std::flat_map<int, std::string> m{{1, "a"}, {2, "b"}, {3, "c"}};
    auto c = std::move(m).extract();
    std::println("extract 后 m.size={} c.keys.size={}", m.size(), c.keys.size());
    c.keys.push_back(9);
    c.values.push_back("z");
    m.replace(std::move(c.keys), std::move(c.values));
    std::println("replace 后 size={} at(9)={}", m.size(), m.at(9));
}
