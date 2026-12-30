// 每个测试自己造一个 Logger，作用域结束就销毁
#include "logger.h"

int test_logger_can_be_silenced() {
    Logger l;
    l.enable(false);
    l.log("test1: should not print");
    return 0;
}

int test_logger_prints_by_default() {
    Logger l;
    l.log("test2: should print");
    return 0;
}

int main() {
    test_logger_can_be_silenced();
    test_logger_prints_by_default();
    return 0;
}
