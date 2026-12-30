// Ineffective C++ 10 - 业务用完了，缓存还攥着
//
// 写这段代码的人做了一个缓存，查询的时候顺手把结果塞进去。
// 可他只加不减，10 轮业务每轮 1000 个新 key，缓存涨到 10000 条，
// 而业务只用最后一轮的 1000 条。前面 9000 条的白占着内存，谁也不会再读。
// 这不是泄漏(程序退出时会释放)，是「该淘汰的没淘汰」。
//
// 用法: ./ineffective   (跑 10 轮看缓存大小和占的内存)

#include <cstdio>
#include <map>
#include <string>

std::map<int, std::string> cache;

std::string load(int k) {
    return "value_" + std::to_string(k);
}

const std::string& get(int k) {
    auto it = cache.find(k);
    if (it == cache.end()) {
        it = cache.emplace(k, load(k)).first; // 只加
    }
    return it->second; // 不减
}

int main() {
    for (int round = 0; round < 10; ++round) {
        for (int i = 0; i < 1000; ++i) {
            get(round * 1000 + i); // 每轮 1000 个新 key
        }
        std::printf("round %d: cache size=%zu\n", round, cache.size());
    }
    std::printf("final: %zu entries, only the last 1000 will ever be read again\n", cache.size());
    return 0;
}
