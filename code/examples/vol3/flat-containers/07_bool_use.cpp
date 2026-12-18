// 07-flat-map-vs-map-differences 的示例：flat_map 配 bool 当值类型，一用就报错

#include <flat_map>
#include <print>

int main() {
    std::flat_map<int, bool> m{{1, true}, {2, false}};
    m[3] = true;
    for (auto&& [k, v] : m) {
        std::print("({},{}) ", k, v);
    }
    std::println("");
}
