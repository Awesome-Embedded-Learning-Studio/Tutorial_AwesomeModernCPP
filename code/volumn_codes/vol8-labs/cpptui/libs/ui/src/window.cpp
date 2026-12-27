#include "cpptui/window.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "cpptui/box.hpp"
#include "cpptui/canvas.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/painter.hpp"
#include "cpptui/widget.hpp"

namespace cpptui {
namespace {

constexpr int kCloseWidth    = 3;
constexpr int kBorderWidth   = 1;
constexpr int kMinimumWidth  = 14;
constexpr int kMinimumHeight = 4;

}  // namespace

Window::Window(std::string title, Size desired, WindowKind kind)
    : title_(std::move(title)), kind_(kind), desired_(desired) {}

Box& Window::content() {
    return content_;
}

Rect Window::bounds() const {
    return bounds_;
}

bool Window::modal() const {
    return kind_ == WindowKind::kModal;
}

void Window::fit(Size screen) {
    bounds_.width         = std::min(screen.columns, std::max(kMinimumWidth, desired_.columns));
    bounds_.height        = std::min(screen.rows, std::max(kMinimumHeight, desired_.rows));
    const int kRightmost  = screen.columns - bounds_.width;
    const int kBottommost = screen.rows - bounds_.height;
    bounds_.left          = centered_ ? kRightmost / 2 : std::clamp(bounds_.left, 0, kRightmost);
    bounds_.top           = centered_ ? kBottommost / 2 : std::clamp(bounds_.top, 0, kBottommost);
    content_.arrange(bounds_.inset(kBorderWidth, kBorderWidth));
}

void Window::place(Rect requested, Size screen, bool resizing) {
    centered_ = false;
    bounds_   = requested;
    if (resizing) {
        desired_ = {.columns = requested.width, .rows = requested.height};
    }
    fit(screen);
}

bool Window::close_hit(Point point) const {
    if (bounds_.width < kMinimumWidth || bounds_.height < kMinimumHeight) {
        return false;
    }
    const int kRight = bounds_.left + bounds_.width - kBorderWidth;
    return point.row == bounds_.top && point.column >= kRight - kCloseWidth &&
           point.column < kRight;
}

bool Window::grip_hit(Point point) const {
    return point.column == bounds_.left + bounds_.width - 1 &&
           point.row == bounds_.top + bounds_.height - 1;
}

void Window::render(Canvas& canvas, const Scene& scene, bool active) const {
    Painter     frame(canvas, bounds_);
    const auto& theme = scene.theme;
    const Style kEdge{
        .foreground = active ? theme.accent() : theme.divider,
        .background = theme.paper,
    };
    frame.fill({.foreground = theme.text, .background = theme.paper});
    frame.border(kEdge);
    if (frame.width() >= kMinimumWidth && frame.height() >= kMinimumHeight) {
        const Style kTitle{
            .foreground = active ? theme.paper : theme.muted,
            .background = active ? theme.accent() : theme.panel,
        };
        frame.line(0, kTitle);
        frame.text(kBorderWidth, 0, title_, kTitle);
        frame.text(frame.width() - kCloseWidth - kBorderWidth, 0, "[x]", kTitle);
        frame.text(frame.width() - 1, frame.height() - 1, "◢", kEdge);
    }
    content_.render(canvas, scene);
}

}  // namespace cpptui
