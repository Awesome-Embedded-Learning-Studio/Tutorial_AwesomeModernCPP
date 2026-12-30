#pragma once
// Ineffective C++ 37 的修法 - 一个函数，一个分隔符参数
#include <string>
#include <vector>

inline std::vector<std::string> parse_csv(const std::string& line, char delim = ',') {
    std::vector<std::string> out;
    std::string cur;
    for (char c : line) {
        if (c == delim) {
            out.push_back(cur);
            cur.clear();
        } else
            cur += c;
    }
    out.push_back(cur);
    return out;
}
