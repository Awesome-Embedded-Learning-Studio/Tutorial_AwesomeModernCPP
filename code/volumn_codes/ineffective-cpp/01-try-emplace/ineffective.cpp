// Ineffective C++ 01 - 缓存命中了，try_emplace(key, load(key)) 还在加载数据
//
// 写这段代码的人想要的是一个缓存:键在就用缓存，不在就加载。
// try_emplace 的插入语义确实如此，可它的第二个参数是普通的函数参数，
// 函数参数在调用之前总是会被求值，命中与否都要先把 load(key) 跑一遍。
//
// 用法: ./ineffective [命中率百分比，默认 0]
//       键空间固定 100 个，访问 10000 次，按给定的命中率决定访问哪些键。

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>

int main(int argc, char** argv) {
    const int hit_percent = argc > 1 ? std::atoi(argv[1]) : 0;
    const int key_space = 100;
    const int accesses = 10000;
    // 命中率 hit_percent 的意思是:前 key_space*hit_percent/100 个键被反复访问，
    // 剩下的访问落在从未见过的键上(这里用不断往后延伸的键模拟冷键)。
    const int hot_keys = key_space * hit_percent / 100;

    std::unordered_map<int, int> cache;
    long loads = 0;
    auto load = [&](int key) {
        ++loads;
        return key * 2; // 真实项目里这里可能是读文件、查数据库
    };

    int cold_key = key_space; // 冷键从 key_space 往后数，保证都是未缓存的
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < accesses; ++i) {
        const int key = (hot_keys > 0 && i % 100 < hit_percent) ? (i % hot_keys) : cold_key++;
        cache.try_emplace(key, load(key)); // 看着像"不在才加载"，实际每次都调 load
    }
    const auto t1 = std::chrono::steady_clock::now();

    std::printf("hit_rate=%3d%% entries=%5zu loads=%5ld ms=%.3f\n", hit_percent, cache.size(),
                loads, std::chrono::duration<double, std::milli>(t1 - t0).count());
    return 0;
}
