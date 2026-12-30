#include "user.h"

// 模块 1:注册
bool register_user(User& u) {
    return Email::valid(u.email.str());
}
// 模块 2:登录
std::string login_key(const User& u) {
    return u.email.str();
}
// 模块 3:通知
void notify(const User& u, const std::string& msg) {
    std::printf("to %s: %s\n", u.email.str().c_str(), msg.c_str());
}
// 模块 4:搜索
bool matches(const User& u, const std::string& prefix) {
    return u.email.starts_with(prefix);
}
// 模块 5:统计
std::string domain_of(const User& u) {
    return u.email.domain();
}
// 模块 6:导出
std::string csv_escape(const User& u) {
    return u.email.csv();
}
