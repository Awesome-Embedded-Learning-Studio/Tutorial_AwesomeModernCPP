#pragma once
// Ineffective C++ 48 的修法 - email 的知识集中在一个地方
#include <cstdio>
#include <string>

class Email {
  public:
    static bool valid(const std::string& s) { return s.find('@') != std::string::npos; }
    static Email parse(const std::string& s) { return Email(s); }
    const std::string& str() const { return s_; }
    std::string domain() const {
        auto at = s_.find('@');
        return at == std::string::npos ? "" : s_.substr(at + 1);
    }
    bool starts_with(const std::string& p) const { return s_.compare(0, p.size(), p) == 0; }
    std::string csv() const { return "\"" + s_ + "\""; }

  private:
    explicit Email(const std::string& s) : s_(s) {}
    std::string s_;
};

struct User {
    std::string name;
    Email email; // 已经是 Email 了
};
