#include "user.h"
#include <regex>

// 模块 1:注册,自己验证 email 格式
bool register_user(User& u) {
    if (u.email.find('@') == std::string::npos)
        return false; // 直接读 string
    return true;
}
// 模块 2:登录,用 email 查用户
std::string login_key(const User& u) {
    return u.email; // 直接读 string
}
// 模块 3:通知,往 email 发邮件
void notify(const User& u, const std::string& msg) {
    std::printf("to %s: %s\n", u.email.c_str(), msg.c_str()); // 直接读 string
}
// 模块 4:搜索,按 email 前缀搜
bool matches(const User& u, const std::string& prefix) {
    return u.email.compare(0, prefix.size(), prefix) == 0; // 直接读 string
}
// 模块 5:统计,按域名分组
std::string domain_of(const User& u) {
    auto at = u.email.find('@');
    return at == std::string::npos ? "" : u.email.substr(at + 1); // 直接读 string
}
// 模块 6:导出,CSV 转义
std::string csv_escape(const User& u) {
    return "\"" + u.email + "\""; // 直接读 string
}
