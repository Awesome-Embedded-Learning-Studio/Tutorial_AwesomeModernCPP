// 09-custom-underlying-container 的示例：底层容器换成 deque 的 flat_map

#include <deque>
#include <flat_map>
#include <iostream>
#include <type_traits>

int main() {
    using M = std::flat_map<int, int, std::less<int>, std::deque<int>, std::deque<int>>;
    M m;
    m.emplace(2, 20);
    m.emplace(1, 10);
    std::cout << "deque 底层: " << m.at(1) << ' ' << (m.find(2) != m.end()) << '\n';
    std::cout << "key_container_type 是 deque<int>: "
              << std::is_same_v<M::key_container_type, std::deque<int>> << '\n';
    std::cout << "keys() 返回 const deque<int>&: "
              << std::is_same_v<decltype(m.keys()), const std::deque<int>&> << '\n';
    for (int i = 0; i < 1000; ++i)
        m.emplace(i, i);
    std::cout << "插 1000 个后 size=" << m.size() << " at(999)=" << m.at(999) << '\n';
    return 0;
}
