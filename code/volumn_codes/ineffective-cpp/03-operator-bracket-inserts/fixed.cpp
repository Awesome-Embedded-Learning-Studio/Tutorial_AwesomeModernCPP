// Ineffective C++ 12 的修法
//
// 只查不插用 find，存在性判断用 count 或者 C++20 的 contains。
// operator[] 留给「没有就插」的场景。

#include <cstdio>
#include <map>
#include <string>

int main() {
    std::map<std::string, int> config = {{"timeout", 30}, {"retries", 3}};

    for (int i = 0; i < 100; ++i) {
        auto it = config.find("key_" + std::to_string(i));
        if (it != config.end()) {
            std::printf("found %s = %d\n", it->first.c_str(), it->second);
        }
    }
    std::printf("after 100 find lookups: size=%zu\n", config.size());
    return 0;
}
