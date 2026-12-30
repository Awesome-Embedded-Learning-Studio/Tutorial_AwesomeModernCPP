#pragma once
// Ineffective C++ 39 - 成员函数必须按顺序调，顺序只写在注释里
//
// Connection 必须先 connect 再 send 再 close，可接口本身不表达这个顺序。
// 调用方先 send 后 connect，编译器不报，运行时静默失败(返回 false)，或者更糟:没检查返回值。
#include <cstdio>
#include <string>

class Connection {
  public:
    bool connect(const std::string& addr) {
        if (connected_) {
            std::printf("already connected\n");
            return false;
        }
        addr_ = addr;
        connected_ = true;
        std::printf("connected to %s\n", addr.c_str());
        return true;
    }
    bool send(const std::string& msg) {
        if (!connected_) {
            std::printf("send before connect: SILENT FAILURE\n");
            return false;
        }
        std::printf("sent %s\n", msg.c_str());
        return true;
    }
    bool close() {
        if (!connected_) {
            std::printf("close before connect\n");
            return false;
        }
        connected_ = false;
        std::printf("closed\n");
        return true;
    }

  private:
    bool connected_ = false;
    std::string addr_;
};
