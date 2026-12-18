// 08-why-container-adaptor 的示例：确认适配器里躺着两个独立的容器对象

#include <flat_map>
#include <iostream>
#include <type_traits>
#include <vector>

int main() {
    static_assert(std::is_same_v<std::flat_map<int, int>::key_container_type, std::vector<int>>);
    static_assert(std::is_same_v<std::flat_map<int, int>::mapped_container_type, std::vector<int>>);
    std::flat_map<int, int> m;
    m.emplace(1, 10);
    m.emplace(2, 20);
    std::cout
        << "key_container_type 是 vector<int>: "
        << std::is_same_v<std::flat_map<int, int>::key_container_type, std::vector<int>> << '\n';
    std::cout
        << "mapped_container_type 是 vector<int>: "
        << std::is_same_v<std::flat_map<int, int>::mapped_container_type, std::vector<int>> << '\n';
    std::cout << "keys().data()=" << (void*)m.keys().data()
              << " values().data()=" << (void*)m.values().data() << '\n';
}
