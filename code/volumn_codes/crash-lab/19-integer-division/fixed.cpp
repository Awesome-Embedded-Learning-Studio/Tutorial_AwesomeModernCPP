// 10 - 整数除法的修法
//
// 思路:整数除法的两种坏结局都能在动手之前用两个条件查出来，除数是 0，
// 或者被除数是最小值而除数是 -1。查到了就按业务的意思处理，别让 CPU 替您决定。

#include <climits>
#include <cstdio>
#include <optional>

// 修法一:动手之前检查，把坏情况变成一个明确的"没有结果"
std::optional<int> safe_div(int a, int b) {
    if (b == 0 || (a == INT_MIN && b == -1))
        return std::nullopt;
    return a / b;
}

// 修法二:换一个装得下商的类型。int64 能装下 int 的 INT_MIN 除以 -1
std::optional<long long> safe_div_wide(int a, int b) {
    if (b == 0)
        return std::nullopt;
    return static_cast<long long>(a) / b;
}

// 修法三:取余的场景，INT_MIN % -1 的数学结果就是 0，直接把它写出来
int safe_mod(int a, int b) {
    if (a == INT_MIN && b == -1)
        return 0;
    return a % b; // 调用方保证 b 不为 0
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    auto r1 = safe_div(INT_MIN, -1);
    std::printf("fix 1: INT_MIN / -1 -> %s\n", r1 ? "a value" : "no value");
    auto r2 = safe_div(INT_MIN, 0);
    std::printf("fix 1: INT_MIN / 0 -> %s\n", r2 ? "a value" : "no value");
    auto r3 = safe_div(7, 2);
    std::printf("fix 1: 7 / 2 -> %d\n", *r3);

    auto w = safe_div_wide(INT_MIN, -1);
    std::printf("fix 2: INT_MIN / -1 in wide type -> %lld\n", *w);

    std::printf("fix 3: INT_MIN %% -1 -> %d\n", safe_mod(INT_MIN, -1));
    std::printf("fix 3: INT_MIN %% 7 -> %d\n", safe_mod(INT_MIN, 7));

    std::printf("no division reached the CPU unguarded, exit code will be 0\n");
    return 0;
}
