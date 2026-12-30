// 沿用原来的内存表，与进程环境对照。编译和运行命令见 client.cpp。
#include "client.h"

#include <cstdio>

#include "../layered/disk_storage.h"

int main() {
    DiskStorage storage;
    const auto value = save_and_read(storage);
    std::printf("map: get=%s\n", value.c_str());
    return value == "1" ? 0 : 1;
}
