// Ineffective C++ 10 的修法
//
// 加 LRU 淘汰:超过容量就把最久没用的那条扔掉。
// 缓存稳在容量上下，内存不随轮数涨。

#include <cstdio>
#include <list>
#include <string>
#include <unordered_map>

std::list<int> order; // 最近用的在前面
std::unordered_map<int, std::pair<std::string, std::list<int>::iterator>> cache;
constexpr size_t cap = 1000;

std::string load(int k) {
    return "value_" + std::to_string(k);
}

const std::string& get(int k) {
    auto it = cache.find(k);
    if (it == cache.end()) {
        order.push_front(k);
        auto inserted = cache.emplace(k, std::make_pair(load(k), order.begin()));
        if (cache.size() > cap) { // 超了就淘汰最久没用的
            cache.erase(order.back());
            order.pop_back();
        }
        return inserted.first->second.first;
    }
    order.splice(order.begin(), order, it->second.second); // 命中了挪到前面
    it->second.second = order.begin();
    return it->second.first;
}

int main() {
    for (int round = 0; round < 10; ++round) {
        for (int i = 0; i < 1000; ++i) {
            get(round * 1000 + i);
        }
        std::printf("round %d: cache size=%zu\n", round, cache.size());
    }
    std::printf("final: %zu entries (cap %zu)\n", cache.size(), cap);
    return 0;
}
