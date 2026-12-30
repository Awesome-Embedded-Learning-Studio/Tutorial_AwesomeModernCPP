// 只在本进程用文本键值模拟存储，不提供持久化。编译和运行命令见 client.cpp。
// POSIX setenv：https://man7.org/linux/man-pages/man3/setenv.3.html
#include "client.h"

#include <cstdio>
#include <stdexcept>
#include <stdlib.h>

struct EnvStorage : IStorage {
    void put(const std::string& key, const std::string& value) override {
        if (::setenv(("IC33_" + key).c_str(), value.c_str(), 1) != 0) {
            throw std::runtime_error("setenv failed");
        }
    }

    std::string get(const std::string& key) override {
        const char* value = ::getenv(("IC33_" + key).c_str());
        return value ? value : "";
    }
};

int main() {
    EnvStorage storage;
    const auto value = save_and_read(storage);
    const char* stored = ::getenv("IC33_a");
    std::printf("env: get=%s IC33_a=%s\n", value.c_str(), stored ? stored : "(missing)");
    return stored && value == "1" && value == stored ? 0 : 1;
}
