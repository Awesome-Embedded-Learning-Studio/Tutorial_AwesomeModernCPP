#include "cpptui/box.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "cpptui/canvas.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/painter.hpp"
#include "cpptui/widget.hpp"

namespace cpptui {

Box::Box(Axis axis, int gap) : Widget(false), axis_(axis), gap_(std::max(0, gap)) {}

void Box::padding(int horizontal, int vertical) {
    horizontal_ = std::max(0, horizontal);
    vertical_   = std::max(0, vertical);
    reflow();
}

void Box::title(std::string text) {
    title_ = std::move(text);
    reflow();
}

void Box::axis(Axis axis) {
    axis_ = axis;
    reflow();
}

void Box::append(Length length, std::unique_ptr<Widget> node) {
    if (length.cells < 0 || length.weight < 0 || (length.cells > 0 && length.weight > 0)) {
        throw std::invalid_argument("Choose either a fixed size or a flexible track");
    }
    children_.push_back({.length = length, .node = std::move(node)});
    reflow();
}

void Box::arrange(Rect bounds) {
    Widget::arrange(bounds);
    reflow();
}

void Box::reflow() {
    if (children_.empty()) {
        return;
    }
    const int    kBorder    = title_.empty() ? 0 : 1;
    const auto   kBody      = bounds().inset(kBorder, kBorder).inset(horizontal_, vertical_);
    const bool   kRow       = axis_ == Axis::kRow;
    const int    kAvailable = kRow ? kBody.width : kBody.height;
    std::int64_t fixed      = static_cast<std::int64_t>(children_.size() - 1) * gap_;
    std::int64_t weight     = 0;
    for (const auto& child : children_) {
        fixed += child.length.cells;
        weight += child.length.weight;
    }
    auto extra  = std::max<std::int64_t>(0, kAvailable - fixed);
    int  offset = 0;
    for (const auto& child : children_) {
        int count = child.length.cells;
        if (child.length.weight > 0) {
            // Use the remaining budget. The final flexible child receives the rounding remainder.
            count = static_cast<int>((extra * child.length.weight) / weight);
            extra -= count;
            weight -= child.length.weight;
        }
        count     = std::min(count, kAvailable - offset);
        auto area = kBody;
        if (kRow) {
            area.left += offset;
            area.width = count;
        } else {
            area.top += offset;
            area.height = count;
        }
        child.node->arrange(area);
        offset += count;
        offset += std::min(gap_, kAvailable - offset);
    }
}

void Box::collect(std::vector<Widget*>& order) {
    if (enabled() && !bounds().empty()) {
        for (const auto& child : children_) {
            child.node->collect(order);
        }
    }
}

void Box::render(Canvas& canvas, const Scene& scene) const {
    Widget::render(canvas, scene);
    auto child_scene    = scene;
    child_scene.enabled = scene.enabled && enabled();
    for (const auto& child : children_) {
        child.node->render(canvas, child_scene);
    }
}

void Box::tick() {
    if (!enabled() || bounds().empty()) {
        return;
    }
    // The callback may append another child. It starts ticking with the next frame.
    const auto kCount = children_.size();
    for (std::size_t i = 0; i < kCount; ++i) {
        auto& node = *children_[i].node;
        if (node.enabled() && !node.bounds().empty()) {
            node.tick();
        }
    }
}

void Box::paint(Painter& painter, const Look& look) const {
    if (title_.empty()) {
        return;
    }
    const auto& theme = look.theme;
    painter.border({.foreground = theme.divider, .background = theme.paper});
    constexpr int kTitleInset = 2;
    painter.text(kTitleInset, 0, " " + title_ + " ",
                 {.foreground = theme.accent(), .background = theme.paper});
}

}  // namespace cpptui
