#pragma once
// Ineffective C++ 33 的修法 - 直接用，不加接口不加转发
#include <map>
#include <string>

struct DiskStorage {
    void put(const std::string& k, const std::string& v) { data_[k] = v; }
    std::string get(const std::string& k) { return data_.count(k) ? data_[k] : ""; }
    std::map<std::string, std::string> data_;
};
