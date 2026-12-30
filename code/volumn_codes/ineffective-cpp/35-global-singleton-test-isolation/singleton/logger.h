#pragma once
// Ineffective C++ 35 - 全局单例 Logger，测试之间互相污染
//
// Logger::instance() 返回函数内 static，全局就一份。测试 1 把它关了，测试 2 跑的时候还是关的。
// 单例把「状态」和「生命周期」都藏在了全局，测试没法控制。
#include <cstdio>
#include <string>

class Logger {
  public:
    static Logger& instance() {
        static Logger l;
        return l;
    }
    void log(const std::string& s) {
        if (enabled_)
            std::printf("[log] %s\n", s.c_str());
    }
    void enable(bool e) { enabled_ = e; }

  private:
    Logger() { std::printf("Logger created\n"); }
    ~Logger() { std::printf("Logger destroyed\n"); }
    bool enabled_ = true;
};
