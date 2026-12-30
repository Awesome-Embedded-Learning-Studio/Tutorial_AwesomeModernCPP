// Ineffective C++ 01 的修法
//
// 思路:把"要不要加载"的判断放在调用之前，只有真的缺数据时才去加载。
// 写法:先用 find 查，缺了再 emplace。C++26 之前没有惰性版本的 try_emplace，
// 所以自己封一个带可调用对象的 get_or_load_find，只有这一种修法。

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <unordered_map>
#include <utility>

// find 之后决定加不加载
template <class Map, class Key, class F>
typename Map::mapped_type& get_or_load_find(Map& map, const Key& key, F&& load) {
    auto it = map.find(key);
    if (it == map.end())
        it = map.emplace(key, load(key)).first;
    return it->second;
}

int main(int argc, char** argv) {
    const int hit_percent = argc > 1 ? std::atoi(argv[1]) : 0;
    const int key_space = 100;
    const int accesses = 10000;
    const int hot_keys = key_space * hit_percent / 100;

    std::unordered_map<int, int> cache;
    long loads = 0;
    auto load = [&](int key) {
        ++loads;
        return key * 2;
    };

    int cold_key = key_space;
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < accesses; ++i) {
        const int key = (hot_keys > 0 && i % 100 < hit_percent) ? (i % hot_keys) : cold_key++;
        int& value = get_or_load_find(cache, key, load);
        (void)value;
    }
    const auto t1 = std::chrono::steady_clock::now();

    std::printf("hit_rate=%3d%% entries=%5zu loads=%5ld ms=%.3f\n", hit_percent, cache.size(),
                loads, std::chrono::duration<double, std::milli>(t1 - t0).count());
    return 0;
}
