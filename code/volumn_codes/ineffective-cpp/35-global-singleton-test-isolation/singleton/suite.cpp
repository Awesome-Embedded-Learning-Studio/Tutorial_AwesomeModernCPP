// 两个测试在同一进程里跑
#include "logger.h"

int test_logger_can_be_silenced() {
    Logger::instance().enable(false);
    Logger::instance().log("test1: should not print");
    return 0;
}

int test_logger_prints_by_default() {
    Logger::instance().log("test2: SHOULD print, but test1 turned it off");
    return 0;
}

int main() {
    test_logger_can_be_silenced();
    test_logger_prints_by_default();
    return 0;
}
