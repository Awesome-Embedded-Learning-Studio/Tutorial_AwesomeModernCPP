// 09-custom-underlying-container 的示例：键是 string 时 string 容器被断言拦下

#include <flat_set>
#include <string>

int main() {
    std::flat_set<std::string, std::less<std::string>, std::string> s;
    return 0;
}
