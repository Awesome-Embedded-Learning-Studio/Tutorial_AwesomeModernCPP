// 06-why-keys-values-split 的示例：比较两个容器解引用结果的大小

#include <flat_map>
#include <map>
#include <print>
#include <string>

int main() {
    std::flat_map<int, std::string> fm;
    std::map<int, std::string> tm;
    std::println("flat_map sizeof(*it) = {}", sizeof(*fm.begin()));
    std::println("map      sizeof(*it) = {}", sizeof(*tm.begin()));
}
