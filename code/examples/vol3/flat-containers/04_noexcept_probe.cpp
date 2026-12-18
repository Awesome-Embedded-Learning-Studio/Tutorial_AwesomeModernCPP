// 04-why-insert-is-slow 的示例：检查 pair 的移动操作标没标 noexcept

#include <cstdio>
#include <string>
#include <type_traits>
#include <utility>

int main() {
    std::printf(
        "pair<int,int> 移动赋值不抛: %d\n",
        noexcept(std::declval<std::pair<int, int>&>() = std::declval<std::pair<int, int>&&>()));
    std::printf("pair<int,int> 移动构造不抛: %d\n",
                std::is_nothrow_move_constructible_v<std::pair<int, int>>);
    std::printf("pair<string,string> 移动赋值不抛: %d\n",
                noexcept(std::declval<std::pair<std::string, std::string>&>() =
                             std::declval<std::pair<std::string, std::string>&&>()));
}
