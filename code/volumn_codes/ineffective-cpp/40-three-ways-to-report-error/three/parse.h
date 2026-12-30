#pragma once
// Ineffective C++ 40 - 一个函数，三种报告错误的方式同时用
//
// parse_int 返回 bool 表示成没成，err 输出参数写错误消息，g_last_error 全局变量也写一份。
// 调用方该信哪个？三个都检查？有的调用方只看返回值，有的只看 err，有的只看 g_last_error。
#include <cstdio>
#include <string>

inline thread_local std::string g_last_error;

inline bool parse_int(const std::string& s, int& out, std::string* err = nullptr) {
    if (s.empty()) {
        g_last_error = "empty input";
        if (err)
            *err = "empty input";
        return false;
    }
    int v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') {
            g_last_error = "non-digit at '" + std::string(1, c) + "'";
            if (err)
                *err = "non-digit";
            return false;
        }
        v = v * 10 + (c - '0');
    }
    out = v;
    g_last_error.clear();
    if (err)
        err->clear();
    return true;
}
