// 04-why-insert-is-slow 的示例：问编译器 int 和 string 是不是平凡可拷贝

#include <cstdio>
#include <string>
#include <type_traits>

int main() {
    std::printf("is_trivially_copyable_v<int>=%d\n", std::is_trivially_copyable_v<int>);
    std::printf("is_trivially_copyable_v<std::string>=%d\n",
                std::is_trivially_copyable_v<std::string>);
}
