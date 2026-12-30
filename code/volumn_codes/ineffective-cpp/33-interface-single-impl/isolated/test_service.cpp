// 只去掉 Facade，验证 Service 仍能接受原来的替身。
// g++ -std=c++17 -O2 isolated/test_service.cpp -o /tmp/ic33_service
// 运行 /tmp/ic33_service，预期只对 a 写一次，读回 mock。
#include <cstdio>

#include "../layered/service.h"
#include "../test/mock.h"

int main() {
    MockStorage mock;
    Service service(mock);
    service.put("a", "1");
    const auto value = service.get("a");
    std::printf("service: puts=%d key=%s get=%s\n", mock.puts_, mock.last_.c_str(), value.c_str());
    return mock.puts_ == 1 && mock.last_ == "a" && value == "mock" ? 0 : 1;
}
