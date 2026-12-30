// auto 的坑:vector<bool>::reference 是 proxy,auto 推成 proxy 不是 bool
#include <cstdio>
#include <type_traits>
#include <vector>

int main() {
    std::vector<bool> v{true, false};

    auto b = v[0]; // b 是 std::vector<bool>::reference，指向 v[0] 的代理
    bool c = v[0]; // 显式 bool，拷贝出来

    static_assert(!std::is_same_v<decltype(b), bool>);
    static_assert(std::is_same_v<decltype(c), bool>);

    v[0] = false; // 改 v[0]
    std::printf("after v[0]=false: auto b=%d, bool c=%d\n", static_cast<bool>(b), c);
    std::puts("auto b followed v[0]; bool c kept the old value");
    return 0;
}
