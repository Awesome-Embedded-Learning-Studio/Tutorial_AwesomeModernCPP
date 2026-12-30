#pragma once
#include "../layered/storage.h"
#include <cstdio>

struct MockStorage : IStorage {
    void put(const std::string& k, const std::string& v) override {
        ++puts_;
        last_ = k;
    }
    std::string get(const std::string&) override { return "mock"; }
    int puts_ = 0;
    std::string last_;
};
