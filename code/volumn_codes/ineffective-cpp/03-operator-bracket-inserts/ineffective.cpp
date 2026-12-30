// Ineffective C++ 12 - 只想查一个键，查询完容器变大了
//
// 写这段代码的人要查配置里有没有某个键，顺手写了 config["key"]。
// 可 std::map 的 operator[] 在键不存在时会插入一个默认值，查询变成了写操作。
// 查 100 个不存在的键，容器就多了 100 条垃圾。多线程下更糟:两个线程同时
// 用 operator[] 查同一个不存在的键，是写同一个容器，data race。
// 修法是 find、count、contains(C++20)，真要「没有就插」才用 operator[]。
//
// 用法: ./ineffective

#include <cstdio>
#include <map>
#include <string>

int main() {
    std::map<std::string, int> config = {{"timeout", 30}, {"retries", 3}};

    // 查 100 个不存在的键，用 operator[]
    for (int i = 0; i < 100; ++i) {
        int v = config["key_" + std::to_string(i)]; // 键不存在，插入默认值 0
        (void)v;
    }
    std::printf("after 100 operator[] lookups: size=%zu\n", config.size());

    // 对照:find 不插入
    std::map<std::string, int> config2 = {{"timeout", 30}, {"retries", 3}};
    for (int i = 0; i < 100; ++i) {
        auto it = config2.find("key_" + std::to_string(i));
        (void)it;
    }
    std::printf("after 100 find lookups:      size=%zu\n", config2.size());

    return 0;
}
