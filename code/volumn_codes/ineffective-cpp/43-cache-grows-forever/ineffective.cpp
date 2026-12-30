// Ineffective C++ 44 - 缓存有淘汰，可内存还是一直在涨
//
// 写这段代码的人吸取了教训，给缓存加了 LRU 淘汰，上限 1000 条。
// 可长期跑下来内存还是涨:淘汰的条目 erase 掉了，可 key 的字符串存在另一个「索引」map 里，
// 那个 map 只加不减。跑了 10 万次请求，缓存稳在 1000 条，索引涨到 10 万条。
// 淘汰只淘汰了一半，另一半没人管。
//
// 用法: ./ineffective   (10 万次请求，每次一个新 key，打印缓存和索引的大小)

#include <cstdio>
#include <list>
#include <random>
#include <string>
#include <unordered_map>

struct Cache {
    size_t cap;
    std::list<std::string> order; // LRU 顺序
    std::unordered_map<std::string, std::pair<std::string, std::list<std::string>::iterator>> data;
    std::unordered_map<std::string, size_t> key_stats; // 每个 key 被访问几次，只加不减
    size_t evictions = 0;

    explicit Cache(size_t c) : cap(c) {}

    std::string get(const std::string& k) {
        ++key_stats[k]; // 索引，淘汰的时候不清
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
            data.erase(order.back());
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
        c.get("key_" + std::to_string(rng() % 1000000)); // 几乎每次都是新 key
    }
    std::printf("cache size=%zu (cap %zu), evictions=%zu\n", c.data.size(), c.cap, c.evictions);
    std::printf("key_stats size=%zu\n", c.key_stats.size());
    std::printf("order size=%zu\n", c.order.size());
    return 0;
}
