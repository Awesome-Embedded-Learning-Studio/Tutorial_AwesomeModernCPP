#pragma once
// Ineffective C++ 34 - 创建一个 Config，要经过三层工厂
//
// ConfigFactory 按 name 造 Config，FactoryRegistry 持有 ConfigFactory，RegistryFactory 持有
// Registry。 三层工厂的理由是「以后能换实现、能按名字注册多种 Config」，可这个项目只有一种 Config。
// 而且 create 是 static，连测试时换 mock 都做不到。
#include <memory>
#include <string>

struct Config {
    int timeout;
    std::string name;
};

struct ConfigFactory {
    static std::unique_ptr<Config> create(const std::string& name) {
        auto c = std::make_unique<Config>();
        c->timeout = 30;
        c->name = name;
        return c;
    }
};

struct FactoryRegistry {
    static ConfigFactory& config() {
        static ConfigFactory f;
        return f;
    }
};

struct RegistryFactory {
    static FactoryRegistry& get() {
        static FactoryRegistry r;
        return r;
    }
};
