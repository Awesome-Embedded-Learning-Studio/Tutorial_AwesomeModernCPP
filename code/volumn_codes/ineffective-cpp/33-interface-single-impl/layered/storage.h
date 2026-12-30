#pragma once
// Ineffective C++ 33 - 分层版的存储接口和两层转发
//
// 分层版主程序只用 DiskStorage，Service 和 Facade 各包一层。
// 每一层都是转发:Service::put 调 storage_.put，Facade::put 调 service_.put。
// isolated/ 复用这个接口，分别验证去掉一层和两层以后还能不能换实现。
#include <string>

struct IStorage {
    virtual ~IStorage() = default;
    virtual void put(const std::string& k, const std::string& v) = 0;
    virtual std::string get(const std::string& k) = 0;
};
