// Ineffective C++ 27：只测两种算法，缺少请求中等待的时间。
// GCC 16.2.1: g++ -std=c++17 -O2 -Wall -Wextra -pthread ineffective.cpp -o /tmp/local27
// 运行 /tmp/local27，检查两种算法的校验和是否相同。

#include "request.hpp"

int main() {
    const auto [slow, fast] = compare(std::chrono::microseconds{0});
    std::printf("compute: slow %.2f us, fast %.2f us, speedup %.3fx\n", slow.compute_us,
                fast.compute_us, slow.compute_us / fast.compute_us);
}
