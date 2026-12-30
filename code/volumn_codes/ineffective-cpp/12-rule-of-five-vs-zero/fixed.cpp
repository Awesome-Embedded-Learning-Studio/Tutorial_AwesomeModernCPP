// Ineffective C++ 07 的修法
//
// 零法则:成员用 unique_ptr(或者直接存值)，析构、复制、移动全部不用写。
// unique_ptr 不可复制，想复制得显式写，不会再悄悄浅拷贝。
// 想要可复制的值语义，直接存 std::string，编译器生成的复制就是深拷贝。

#include <cstdio>
#include <memory>
#include <string>

struct Owner {
    std::unique_ptr<std::string> p = std::make_unique<std::string>("hello");
    // 零法则：什么都不写
};

int main() {
    Owner a;
    // Owner b = a;    // 编不过：unique_ptr 不可复制，编译器拦住了
    Owner b = std::move(a); // 移动是允许的
    std::printf("moved, a.p=%p b.p=%p\n", static_cast<void*>(a.p.get()),
                static_cast<void*>(b.p.get()));
    return 0; // 各管各的，不 double free
}
