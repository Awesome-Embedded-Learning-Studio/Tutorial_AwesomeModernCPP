#pragma once
// Ineffective C++ 43 的修法 - 同一个进程里，直接传结构体
#include <cstdint>
#include <cstdio>

struct Packet {
    uint32_t seq;
    uint32_t len;
    int32_t payload[3];
};
