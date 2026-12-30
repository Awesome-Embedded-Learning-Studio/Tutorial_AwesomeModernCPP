// 与 test_service.cpp 核对同一组结果，编译和运行命令见 client.cpp。
#include "client.h"

#include <cstdio>

#include "../test/mock.h"

int main() {
    MockStorage mock;
    const auto value = save_and_read(mock);
    std::printf("client: puts=%d key=%s get=%s\n", mock.puts_, mock.last_.c_str(), value.c_str());
    return mock.puts_ == 1 && mock.last_ == "a" && value == "mock" ? 0 : 1;
}
