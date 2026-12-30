#pragma once
// Ineffective C++ 48 - User 的 email 字段要改成 Email 对象，牵动六个模块
//
// User 的 email 原来是 std::string，六个模块各自直接读 user.email、各自验证格式。
// 现在要把 email 改成 Email 对象(带验证和归一化)，六个模块全得改。
#include <cstdio>
#include <string>

struct User {
    std::string name;
    std::string email; // 要改成 Email
};
