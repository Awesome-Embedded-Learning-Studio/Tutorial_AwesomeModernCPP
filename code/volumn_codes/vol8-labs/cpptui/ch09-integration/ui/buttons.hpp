#pragma once
#include <functional>
#include <memory>

#include "../app/run.hpp"

namespace tui {
struct Rect {
    int  x, y, w, h;
    bool contains(int col, int row) const {
        return x <= col && col < x + w && y <= row && row < y + h;
    }
};

struct Button {
    Rect                  box;
    std::string           label;
    std::function<void()> action;
    bool                  pressed = false;
};

struct Row {
    std::vector<std::unique_ptr<Button>> children;
    void add(Rect box, std::string label, std::function<void()> action) {
        children.push_back(std::make_unique<Button>(box, std::move(label), std::move(action)));
    }
};
}  // namespace tui
