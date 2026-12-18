// 07-flat-map-vs-map-differences 的示例：auto 引用绑定结构化绑定编不过

#include <flat_map>
#include <string>

int main() {
    std::flat_map<int, std::string> m{{1, "a"}};
    for (auto& [k, v] : m) {
        (void)k;
        (void)v;
    }
}
