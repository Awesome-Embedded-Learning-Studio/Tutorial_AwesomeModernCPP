// Ineffective C++ 44 的修法
//
// 淘汰的时候把 key_stats 也清掉，索引跟缓存一起淘汰。

#include <cstdio>
#include <list>
#include <random>
#include <string>
#include <unordered_map>

struct Cache {
    size_t cap;
    std::list<std::string> order;
    std::unordered_map<std::string, std::pair<std::string, std::list<std::string>::iterator>> data;
    std::unordered_map<std::string, size_t> key_stats;
    size_t evictions = 0;

    explicit Cache(size_t c) : cap(c) {}

    std::string get(const std::string& k) {
        ++key_stats[k];
        auto it = data.find(k);
        if (it != data.end()) {
            order.splice(order.begin(), order, it->second.second);
            it->second.second = order.begin();
            return it->second.first;
        }
        std::string v = "v_" + k;
        order.push_front(k);
        data[k] = {v, order.begin()};
        if (data.size() > cap) {
            std::string victim = order.back();
            data.erase(victim);
            key_stats.erase(victim); // 索引一起淘汰
            order.pop_back();
            ++evictions;
        }
        return v;
    }
};

int main() {
    Cache c(1000);
    std::mt19937 rng(1);
    for (int i = 0; i < 100000; ++i) {
        c.get("key_" + std::to_string(rng() % 1000000));
    }
    std::printf("cache size=%zu (cap %zu), evictions=%zu\n", c.data.size(), c.cap, c.evictions);
    std::printf("key_stats size=%zu\n", c.key_stats.size());
    std::printf("order size=%zu\n", c.order.size());
    return 0;
}
