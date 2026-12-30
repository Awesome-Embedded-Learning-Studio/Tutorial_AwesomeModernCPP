#pragma once
// Ineffective C++ 43 - 模块之间传二进制数据，经过了两次格式转换
//
// 模块 A 产出 Packet{seq, len, payload[3]}，要传给模块 B。
// A 先把 Packet 序列化成 JSON 字符串，B 再把 JSON 解析回 Packet。
// 两次转换:一次序列化一次解析，JSON 解析一次 2 微秒，是直接传结构体的 50 倍。
// 而且 JSON 里 len 和 payload 的大小可能对不上，解析完还得校验。
#include <cstdint>
#include <cstdio>
#include <string>

struct Packet {
    uint32_t seq;
    uint32_t len;
    int32_t payload[3];
};

inline std::string to_json(const Packet& p) {
    return "{\"seq\":" + std::to_string(p.seq) + ",\"len\":" + std::to_string(p.len) +
           ",\"payload\":[" + std::to_string(p.payload[0]) + "," + std::to_string(p.payload[1]) +
           "," + std::to_string(p.payload[2]) + "]}";
}

// 一个最小的 JSON 解析，只认这个格式
inline Packet from_json(const std::string& s) {
    Packet p{};
    auto find_num = [&](const char* key) -> int64_t {
        auto k = s.find(key);
        if (k == std::string::npos)
            return -1;
        k = s.find(':', k) + 1;
        int64_t v = 0;
        while (k < s.size() && s[k] >= '0' && s[k] <= '9') {
            v = v * 10 + (s[k] - '0');
            ++k;
        }
        return v;
    };
    p.seq = static_cast<uint32_t>(find_num("\"seq\""));
    p.len = static_cast<uint32_t>(find_num("\"len\""));
    auto k = s.find("[");
    for (int i = 0; i < 3 && k != std::string::npos; ++i) {
        int64_t v = 0;
        while (k < s.size() && !(s[k] == '-' || (s[k] >= '0' && s[k] <= '9')))
            ++k;
        bool neg = s[k] == '-';
        if (neg)
            ++k;
        while (k < s.size() && s[k] >= '0' && s[k] <= '9') {
            v = v * 10 + (s[k] - '0');
            ++k;
        }
        p.payload[i] = static_cast<int32_t>(neg ? -v : v);
    }
    return p;
}
