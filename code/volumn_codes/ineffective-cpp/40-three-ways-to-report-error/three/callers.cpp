#include "parse.h"

int main() {
    int a = 0, b = 0, c = 0;
    // 调用方 1:只看返回值
    if (parse_int("42", a))
        std::printf("1: ok %d\n", a);
    // 调用方 2:只看 err
    std::string e;
    parse_int("x", b, &e);
    std::printf("2: err='%s' b=%d\n", e.c_str(), b);
    // 调用方 3:只看全局变量
    parse_int("", c);
    std::printf("3: g_last_error='%s' c=%d\n", g_last_error.c_str(), c);
    // 调用方 4:三个都看,可 err 和 g_last_error 消息不一样
    std::string e2;
    bool ok = parse_int("7y", a, &e2);
    std::printf("4: ok=%d err='%s' g='%s'\n", ok, e2.c_str(), g_last_error.c_str());
    return 0;
}
