#include "cpptui/widget.hpp"

#include <vector>

#include "cpptui/canvas.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/painter.hpp"

namespace cpptui {

Style Look::ink() const {
    if (!enabled) {
        return {.foreground = theme.muted, .background = theme.paper};
    }
    if (pressed && hovered) {
        return {.foreground = theme.paper, .background = theme.warm()};
    }
    return {
        .foreground = focused || hovered ? theme.accent() : theme.text,
        .background = focused || hovered ? theme.selected : theme.panel,
    };
}

Widget::Widget(bool interactive) : interactive_(interactive) {}

Rect Widget::bounds() const {
    return bounds_;
}

bool Widget::enabled() const {
    return enabled_;
}

void Widget::enable(bool enabled) {
    enabled_ = enabled;
}

void Widget::arrange(Rect bounds) {
    bounds_ = bounds;
}

void Widget::collect(std::vector<Widget*>& order) {
    if (interactive_ && enabled_ && !bounds_.empty()) {
        order.push_back(this);
    }
}

void Widget::render(Canvas& canvas, const Scene& scene) const {
    if (bounds_.empty()) {
        return;
    }
    Painter    painter(canvas, bounds_);
    const Look kLook{
        .theme   = scene.theme,
        .focused = scene.focus == this,
        .hovered = scene.hover == this,
        .pressed = scene.pressed == this,
        .enabled = enabled_ && scene.enabled,
    };
    paint(painter, kLook);
}

bool Widget::input(const Event& /*event*/) {
    return false;
}

void Widget::tick() {}

}  // namespace cpptui
