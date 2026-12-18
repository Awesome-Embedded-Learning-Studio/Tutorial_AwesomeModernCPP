// 09-custom-underlying-container 的示例：用 array 当底层容器的只查 flat_set

#include <array>
#include <flat_set>
#include <iostream>

int main() {
    using S = std::flat_set<int, std::less<int>, std::array<int, 4>>;
    S s(std::sorted_unique, std::array<int, 4>{0, 1, 2, 3});
    std::cout << "array 底层 size=" << s.size() << " max_size=" << s.max_size()
              << " contains(2)=" << s.contains(2) << " lower_bound(2)=" << *s.lower_bound(2)
              << '\n';
    int sum = 0;
    for (int v : s)
        sum += v;
    std::cout << "遍历求和=" << sum << '\n';
    return 0;
}
