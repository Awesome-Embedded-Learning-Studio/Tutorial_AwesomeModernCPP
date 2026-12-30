#pragma once
#include "storage.h"

struct DiskStorage : IStorage {
    void put(const std::string& k, const std::string& v) override;
    std::string get(const std::string& k) override;
};
