// 崩溃实验室 12 的对照:memset 直接写在调用点时编译器会不会警告
//
// 正文里引用的两条警告出自这个文件。crash.cpp 把 memset 藏进了 reset_bytes(void*),
// 编译器看不见它抹的是什么,警告就哑了。这里把同一句 memset 直接写在 main 里,
// g++ 的 -Wclass-memaccess 和 clang++ 的 -Wdynamic-class-memaccess 都会响。
//
// g++ -std=c++17 -O0 -Wall -Wextra -c warning_demo.cpp
// clang++ -std=c++17 -O0 -Wall -Wextra -c warning_demo.cpp

#include <cstring>

struct Base {
    virtual void who();
    virtual ~Base() = default;
};

struct Derived : Base {
    int pad = 7;
    void who() override;
};

int main() {
    Derived d;
    std::memset(&d, 0, sizeof d);
    return d.pad;
}
