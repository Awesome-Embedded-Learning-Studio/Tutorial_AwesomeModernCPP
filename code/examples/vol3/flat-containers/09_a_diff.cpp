// 09-custom-underlying-container 的示例：键和值用两种不同的底层容器

#include <deque>
#include <flat_map>
#include <iostream>
#include <string>
#include <vector>

int main() {
    std::flat_map<int, std::string, std::less<int>, std::vector<int>, std::deque<std::string>> m;
    m.emplace(1, "one");
    std::string s = "two";
    m.emplace(2, s);
    std::cout << "两条底层容器类型不同: " << m.at(1) << ' ' << m.at(2) << '\n';
    return 0;
}
