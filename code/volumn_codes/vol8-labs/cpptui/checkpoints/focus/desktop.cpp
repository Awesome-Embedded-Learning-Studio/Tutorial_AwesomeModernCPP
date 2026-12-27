#include "cpptui/desktop.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <variant>
#include <vector>

#include "cpptui/box.hpp"
#include "cpptui/canvas.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/theme.hpp"
#include "cpptui/widget.hpp"

namespace cpptui {

Desktop::Desktop(Size size) : root_(std::make_unique<Box>()) {
    resize(size);
}

void Desktop::resize(Size size) {
    size_ = size;
    root_->arrange({.width = size.columns, .height = size.rows});
}

Box& Desktop::root() {
    return *root_;
}

std::vector<Widget*> Desktop::order() const {
    std::vector<Widget*> result;
    root_->collect(result);
    return result;
}

Widget* Desktop::current() const {
    const auto kOrder = order();
    if (kOrder.empty()) {
        return nullptr;
    }
    return std::ranges::contains(kOrder, root_focus_) ? root_focus_ : kOrder.front();
}

const Widget* Desktop::focused() const {
    return current();
}

void Desktop::traverse(bool backwards) {
    const auto kOrder = order();
    if (kOrder.empty()) {
        return;
    }
    const auto kHere = std::ranges::find(kOrder, root_focus_);
    const auto kIndex =
        kHere == kOrder.end() ? 0U : static_cast<std::size_t>(kHere - kOrder.begin());
    const auto kStep = backwards ? kOrder.size() - 1 : 1U;
    root_focus_      = kOrder[(kIndex + kStep) % kOrder.size()];
}

bool Desktop::update(const Event& event) {
    if (std::holds_alternative<Pointer>(event)) {
        return true;  // Keyboard only until CP16 adds hit testing and capture.
    }
    if (const auto* const kResize = std::get_if<Resize>(&event)) {
        resize(kResize->size);
        return true;
    }
    if (const auto* const kKey = std::get_if<Key>(&event)) {
        if (*kKey == Key::kQuit) {
            return false;
        }
        if (*kKey == Key::kTab || *kKey == Key::kBackTab) {
            traverse(*kKey == Key::kBackTab);
            return true;
        }
    }
    if (auto* target = current(); target && target->input(event)) {
        return true;
    }
    const auto* const kText = std::get_if<TextInput>(&event);
    return kText == nullptr || (kText->text != "q" && kText->text != "Q");
}

Canvas Desktop::frame() const {
    Canvas canvas(size_, {.foreground = kLagoon.text, .background = kLagoon.paper});
    root_->render(canvas, {.theme = kLagoon, .focus = current()});
    return canvas;
}

}  // namespace cpptui
