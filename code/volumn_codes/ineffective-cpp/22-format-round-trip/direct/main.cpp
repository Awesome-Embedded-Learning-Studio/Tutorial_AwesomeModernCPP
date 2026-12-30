#include "wire.h"
#include <chrono>

// 不内联的消费者，让 Packet 真的「传」过去
__attribute__((noinline)) long long consume(const Packet& p) {
    return p.payload[0] + p.payload[2];
}

int main() {
    constexpr int N = 1000000;
    Packet in{1, 3, {100, -200, 300}};
    volatile uint32_t seq_sink = 0;
    long long sink = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < N; ++i) {
        in.seq = static_cast<uint32_t>(i);
        seq_sink = in.seq;   // 让 seq 的写逃逸
        sink += consume(in); // 直接传，没有转换
    }
    auto t1 = std::chrono::steady_clock::now();
    sink += seq_sink;
    std::printf("struct pass: %lld us (sink=%lld)\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()),
                sink);
    return 0;
}
