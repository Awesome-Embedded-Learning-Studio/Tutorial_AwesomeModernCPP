#pragma once
// Ineffective C++ 35 的修法 - 普通类，谁用谁造
#include <cstdio>
#include <string>

class Logger {
  public:
    Logger() { std::printf("Logger created\n"); }
    ~Logger() { std::printf("Logger destroyed\n"); }
    void log(const std::string& s) {
        if (enabled_)
            std::printf("[log] %s\n", s.c_str());
    }
    void enable(bool e) { enabled_ = e; }

  private:
    bool enabled_ = true;
};
