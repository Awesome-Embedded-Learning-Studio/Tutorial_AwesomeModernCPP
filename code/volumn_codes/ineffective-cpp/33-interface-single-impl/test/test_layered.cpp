// 分层版:mock 换掉 DiskStorage，Service 和 Facade 不知道
#include "../layered/facade.h"
#include "mock.h"

int main() {
    MockStorage m;
    Service s(m);
    Facade f(s);
    f.put("x", "1");
    bool ok = f.get("x") == "mock" && m.puts_ == 1;
    std::printf("layered test: %s\n", ok ? "pass" : "fail");
    return ok ? 0 : 1;
}
