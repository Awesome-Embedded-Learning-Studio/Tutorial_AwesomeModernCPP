// 09-custom-underlying-container 的示例：用 string 当键容器，键是 char

#include <flat_map>
#include <iostream>
#include <string>
#include <type_traits>
#include <vector>

int main() {
    using M = std::flat_map<char, int, std::less<char>, std::string, std::vector<int>>;
    static_assert(std::is_same_v<M::key_container_type::value_type, char>);
    M m;
    m.emplace('c', 3);
    m.emplace('a', 1);
    std::cout << "string 当 KeyContainer: begin=" << m.begin()->first << " at(c)=" << m.at('c')
              << " keys()=" << m.keys() << '\n';
    m.erase('a');
    std::cout << "erase 后 keys()=" << m.keys() << " size=" << m.size() << '\n';
    return 0;
}
