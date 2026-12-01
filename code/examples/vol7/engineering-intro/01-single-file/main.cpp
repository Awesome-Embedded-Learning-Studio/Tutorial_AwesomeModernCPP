#include <iostream>
#include <string>

std::string greet(const std::string& name) {
    return "你好，" + name + "！";
}

int main() {
    std::cout << greet("世界") << '\n';
    return 0;
}
