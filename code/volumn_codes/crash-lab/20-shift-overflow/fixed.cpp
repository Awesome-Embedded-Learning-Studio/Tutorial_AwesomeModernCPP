// 崩溃实验室 19 的修法
//
// 移位数必须小于类型宽度。要 2 的 32 次方，用 64 位类型写 1LL << 32。

#include <cstdint>
#include <cstdio>

int main() {
    int64_t x = int64_t(1) << 32; // 64 位类型，移 32 位合法
    std::printf("1LL<<32=%lld\n", static_cast<long long>(x));
    return 0;
}
