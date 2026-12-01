#include <cstdio>
#include <string>
#include <string_view>

std::string make_greeting() {
    return "hello";
}

int main() {
    std::string_view view = make_greeting(); // 悬空：临时 string 语句末销毁
    std::printf("%s\n", view.data());
    return 0;
}
