// 07-flat-map-vs-map-differences 的示例：keys 和 values 交出两条数组

#include <flat_map>
#include <print>
#include <string>

int main() {
    std::flat_map<int, std::string> m{{1, "a"}, {2, "b"}, {3, "c"}};
    std::println("keys = {}", m.keys());
    std::println("values = {}", m.values());
}
