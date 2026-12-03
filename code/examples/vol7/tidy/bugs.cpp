#include <cstdio>
#include <string>

std::string make_greeting() {
    return "hello";
}

int main() {
    const std::string& text = make_greeting(); // bind to temporary: fine (lifetime ext)
    const char* first = text.c_str();
    std::string other = "world";
    text = other; // 重新赋值，first 悬空
    std::printf("%s\n", first);

    const int small = 300;
    const char narrowed = small; // 窄化：300 装不进 char
    std::printf("%d\n", narrowed);
    return 0;
}
