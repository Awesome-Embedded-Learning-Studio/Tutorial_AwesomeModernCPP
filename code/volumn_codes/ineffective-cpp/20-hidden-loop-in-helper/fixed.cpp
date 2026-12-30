// Ineffective C++ 21 的修法
//
// 词典放进 unordered_set，辅助函数里查 O(1)。

#include <chrono>
#include <cstdio>
#include <random>
#include <string>
#include <unordered_set>
#include <vector>

const std::unordered_set<std::string>& get_dict() {
    static std::unordered_set<std::string> dict;
    if (dict.empty()) {
        std::mt19937 rng(5);
        for (int i = 0; i < 2000; ++i)
            dict.insert("key_" + std::to_string(rng() % 100000));
    }
    return dict;
}

bool is_known(const std::string& w) {
    return get_dict().count(w) != 0; // 哈希，O(1)
}

int main() {
    std::mt19937 rng(6);
    std::vector<std::string> words;
    for (int i = 0; i < 2000; ++i)
        words.push_back("key_" + std::to_string(rng() % 100000));

    long long hits = 0;
    auto t0 = std::chrono::steady_clock::now();
    for (const auto& w : words) {
        if (is_known(w))
            ++hits;
    }
    auto t1 = std::chrono::steady_clock::now();
    std::printf("hash set: %lld us\n",
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count()));
    std::printf("hits=%lld\n", hits);
    return 0;
}
