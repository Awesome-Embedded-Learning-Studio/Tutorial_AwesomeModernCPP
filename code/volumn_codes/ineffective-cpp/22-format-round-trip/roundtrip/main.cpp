#include "wire.h"
#include <chrono>

int main() {
    constexpr int N = 1000000;
    Packet in{1, 3, {100, -200, 300}};
    long long sink = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) {
        in.seq = i;
        std::string json = to_json(in); // 转换 1:序列化
        Packet out = from_json(json);   // 转换 2:解析
        sink += out.payload[0] + out.payload[2];
    }
    auto t1 = std::chrono::steady_clock::now();
    std::printf("json round-trip: %lld us (sink=%lld)\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
                sink);
    return 0;
}
