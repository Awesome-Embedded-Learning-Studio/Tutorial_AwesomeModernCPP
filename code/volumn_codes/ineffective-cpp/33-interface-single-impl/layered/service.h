#pragma once
#include "storage.h"

struct Service {
    explicit Service(IStorage& s) : storage_(s) {}
    void put(const std::string& k, const std::string& v) { storage_.put(k, v); } // 转发
    std::string get(const std::string& k) { return storage_.get(k); }            // 转发
    IStorage& storage_;
};
