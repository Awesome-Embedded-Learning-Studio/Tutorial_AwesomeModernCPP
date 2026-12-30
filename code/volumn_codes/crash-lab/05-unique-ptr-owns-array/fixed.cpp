// 05 - unique_ptr<T> 管住了 new T[n] 的修法
//
// 思路:让"这是一串元素"这件事留在类型里,析构才会走 delete[]。

#include <array>
#include <cstdio>
#include <memory>
#include <vector>

struct Widget {
    int value;

    explicit Widget(int v) : value(v) {
        std::printf("  Widget(%d) constructed at %p\n", value, static_cast<void*>(this));
    }

    ~Widget() { std::printf("  ~Widget(%d) destroyed at %p\n", value, static_cast<void*>(this)); }
};

// 修法一:类型写成 unique_ptr<Widget[]>,它的删除器执行的是 delete[]
static void fix_array_version() {
    std::printf("fix 1: unique_ptr<Widget[]>\n");
    std::unique_ptr<Widget[]> p{new Widget[3]{Widget{1}, Widget{2}, Widget{3}}};
    std::printf("  p.get() = %p, p[1].value = %d\n", static_cast<void*>(p.get()), p[1].value);
} // 三个析构都会执行

// 修法二:容器自己记住长度,也自己管理内存
static void fix_vector() {
    std::printf("fix 2: std::vector<Widget>\n");
    std::vector<Widget> v;
    v.reserve(3);
    v.emplace_back(1);
    v.emplace_back(2);
    v.emplace_back(3);
    std::printf("  size = %zu, data = %p\n", v.size(), static_cast<void*>(v.data()));
}

// 修法三:长度在编译期就知道,用 std::array,内存直接放在对象里
static void fix_std_array() {
    std::printf("fix 3: std::array<Widget, 3>\n");
    std::array<Widget, 3> a{Widget{1}, Widget{2}, Widget{3}};
    std::printf("  a[2].value = %d, a.data() = %p\n", a[2].value, static_cast<void*>(a.data()));
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    fix_array_version();
    fix_vector();
    fix_std_array();
    std::printf("every element destroyed, exit code will be 0\n");
    return 0;
}
