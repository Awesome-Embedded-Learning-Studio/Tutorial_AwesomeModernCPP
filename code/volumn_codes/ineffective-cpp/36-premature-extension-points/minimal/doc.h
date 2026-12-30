#pragma once
// Ineffective C++ 36 的修法 - 只有现在用的
#include <cstdio>
#include <string>
#include <vector>

struct Document {
    void add_text(std::string t) { texts_.push_back(std::move(t)); }
    void print() {
        for (auto& t : texts_)
            std::printf("%s\n", t.c_str());
    }

  private:
    std::vector<std::string> texts_;
};
