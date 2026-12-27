#pragma once

#include <cstdint>
#include <string>

#include "cpptui/box.hpp"
#include "cpptui/canvas.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/widget.hpp"

namespace cpptui {

enum class WindowKind : std::uint8_t {
    kFloating,
    kModal,
};

class Window {
public:
    Window(std::string title, Size desired, WindowKind kind);
    [[nodiscard]] Box& content();
    [[nodiscard]] Rect bounds() const;
    [[nodiscard]] bool modal() const;

private:
    friend class Desktop;
    void               place(Rect requested, Size screen, bool resizing);
    void               fit(Size screen);
    void               render(Canvas& canvas, const Scene& scene, bool active) const;
    [[nodiscard]] bool close_hit(Point point) const;
    [[nodiscard]] bool grip_hit(Point point) const;

    std::string title_;
    WindowKind  kind_;
    Size        desired_;
    Rect        bounds_;
    Box         content_;
    Widget*     focus_{};
    Window*     return_to_{};
    bool        centered_{true};
};

}  // namespace cpptui
