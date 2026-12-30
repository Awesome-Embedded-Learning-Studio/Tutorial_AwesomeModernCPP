#pragma once
#include "service.h"

struct Facade {
    explicit Facade(Service& s) : service_(s) {}
    void put(const std::string& k, const std::string& v) { service_.put(k, v); } // 转发
    std::string get(const std::string& k) { return service_.get(k); }            // 转发
    Service& service_;
};
