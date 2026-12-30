// throw 走栈展开，中间栈帧上的 C++ 对象析构都会被调
#include <cstdio>
#include <stdexcept>
#include <string>

struct Guard {
    std::string name;
    explicit Guard(const char* n) : name(n) { std::printf("  construct %s\n", name.c_str()); }
    ~Guard() { std::printf("  destruct  %s\n", name.c_str()); }
};

void inner() {
    Guard g("inner");
    std::puts("  in inner, about to throw");
    throw std::runtime_error("from inner"); // g 的析构会被调
}

int main() {
    Guard outer("outer");
    try {
        inner();
        std::puts("  never printed");
    } catch (const std::exception& e) {
        std::printf("  caught: %s\n", e.what());
    }
    std::puts("  main continues");
    return 0;
}
