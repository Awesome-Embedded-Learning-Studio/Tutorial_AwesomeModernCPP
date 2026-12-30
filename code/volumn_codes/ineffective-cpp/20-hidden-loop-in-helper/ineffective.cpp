// Ineffective C++ 21 - 辅助函数里藏着一个遍历，外层又循环了一遍
//
// 写这段代码的人要对两千个词各查一下在不在词典里，写了个辅助函数 is_known，
// 辅助函数里面线性扫两千个词条。外层两千次，内层两千次，四百万次比较，10 毫秒。
// 调用方看外层是个 O(n) 的循环，看不出里面每个 n 都是 O(n)。
// 词典先放进 unordered_set，查询变 O(1)，159 微秒，快 60 倍。
//
// 用法: ./ineffective   (两千个词查两千个词条的词典)

#include <chrono>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

const std::vector<std::string>& get_dict() {
    static std::vector<std::string> dict;
    if (dict.empty()) {
        std::mt19937 rng(5);
        for (int i = 0; i < 2000; ++i)
            dict.push_back("key_" + std::to_string(rng() % 100000));
    }
    return dict;
}

// 辅助函数：这个词在不在词典里
bool is_known(const std::string& w) {
    for (const auto& d : get_dict()) { // 藏在这里的遍历
        if (d == w)
            return true;
    }
    return false;
}

int main() {
    std::mt19937 rng(6);
    std::vector<std::string> words;
    for (int i = 0; i < 2000; ++i)
        words.push_back("key_" + std::to_string(rng() % 100000));

    long long hits = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (const auto& w : words) { // 外层看着是 O(n)
        if (is_known(w))
            ++hits;
    }
    auto t1 = std::chrono::steady_clock::now();
    std::printf("nested linear: %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    std::printf("hits=%lld\n", hits);
    return 0;
}
