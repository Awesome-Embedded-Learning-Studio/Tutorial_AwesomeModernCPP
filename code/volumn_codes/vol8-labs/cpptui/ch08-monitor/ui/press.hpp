#pragma once
#include "buttons.hpp"

namespace tui {
class Press {
    Button* owner_ = nullptr;

public:
    void cancel() {
        if (owner_)
            owner_->pressed = false;
        owner_ = nullptr;
    }
    void send(Row& row, Pointer p) {
        if (p.action == Pointer::down) {
            cancel();
            for (auto& b : row.children) {
                if (b->box.contains(p.x, p.y)) {
                    owner_ = b.get();
                    break;
                }
            }
        }
        if (!owner_)
            return;
        owner_->pressed = owner_->box.contains(p.x, p.y);
        if (p.action == Pointer::up) {
            Button* clicked = owner_->pressed ? owner_ : nullptr;
            cancel();
            if (clicked)
                clicked->action();
        }
    }
};
}  // namespace tui
