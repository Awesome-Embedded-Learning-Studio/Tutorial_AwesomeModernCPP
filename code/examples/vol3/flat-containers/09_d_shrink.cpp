// 09-custom-underlying-container 的示例：erase 之后底层容器的容量并不缩回

#include <flat_map>
#include <iostream>

int main() {
    std::flat_map<int, int> m;
    for (int i = 0; i < 1000; ++i)
        m.emplace(i, i);
    std::cout << "erase 前 keys().capacity()=" << m.keys().capacity() << '\n';
    m.erase(500);
    std::cout << "erase 一个后 size=" << m.size() << " keys().capacity()=" << m.keys().capacity()
              << '\n';
    return 0;
}
