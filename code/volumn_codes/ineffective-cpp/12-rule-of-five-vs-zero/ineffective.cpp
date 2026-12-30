// Ineffective C++ 07 - 写了析构，忘了复制和移动，浅拷贝 double free
//
// 写这段代码的人管着一个裸指针，知道要写析构函数 delete 它。
// 可他没写复制构造和复制赋值，编译器生成的默认版本是浅拷贝，
// 两个对象的 p 指向同一块内存，一个析构了另一个就成了悬垂指针，再析构就 double free。
// 这就是「三法则」:写了析构、复制构造、复制赋值中的任何一个，另外两个也得写。
// C++11 起多了移动，变成「五法则」。
//
// 治本不是把五个都写全，是别管裸指针:用 unique_ptr 或者直接存值，「零法则」。
//
// 用法: ./ineffective   (开 ASAN 跑能看到 double free)

#include <cstdio>
#include <string>

struct Owner {
    std::string* p;
    Owner() : p(new std::string("hello")) {}
    ~Owner() { delete p; }
    // 没写复制构造和复制赋值，默认是浅拷贝
};

int main() {
    Owner a;
    {
        Owner b = a; // 浅拷贝，b.p == a.p
        std::printf("copied, same pointer=%d\n", a.p == b.p);
    } // b 析构，delete 了 a.p
    std::printf("a.p is now dangling: %p\n", static_cast<void*>(a.p));
    return 0; // a 析构，double free
}
