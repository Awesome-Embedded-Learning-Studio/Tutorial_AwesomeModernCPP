#pragma once
#include <algorithm>
#include <span>
#include <vector>

struct Probe {
    static constexpr int hz = 10;
    std::vector<int>     history;
    unsigned             sample = 0;
    void                 push(int value) {
        if (history.size() == 24 * hz + 1)
            history.erase(history.begin());
        history.push_back(value);
        ++sample;
    }
    std::span<const int> recent(int seconds) const {
        std::size_t wanted = std::clamp(seconds, 0, 24) * hz + 1;
        return std::span(history).last(std::min(wanted, history.size()));
    }
};
