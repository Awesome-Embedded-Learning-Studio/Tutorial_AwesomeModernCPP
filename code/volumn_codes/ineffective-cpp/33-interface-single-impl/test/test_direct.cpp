// 直接版核对 DiskStorage 内存表中的值，不访问文件系统。
#include "../direct/disk_storage.h"
#include <cstdio>

int main() {
    DiskStorage d;
    d.put("x", "1");
    bool ok = d.get("x") == "1" && d.get("missing") == "";
    std::printf("direct test: %s\n", ok ? "pass" : "fail");
    return ok ? 0 : 1;
}
