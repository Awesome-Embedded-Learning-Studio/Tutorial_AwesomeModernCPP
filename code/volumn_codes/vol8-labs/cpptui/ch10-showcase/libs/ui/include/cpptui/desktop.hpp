#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "cpptui/box.hpp"
#include "cpptui/canvas.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/theme.hpp"
#include "cpptui/widget.hpp"
#include "cpptui/window.hpp"

namespace cpptui {

/// The desktop owns every window. The stack records only the visible windows, back to front.
class Desktop {
public:
    explicit Desktop(Size size);
    virtual ~Desktop()                              = default;
    Desktop(const Desktop&)                         = delete;
    Desktop& operator=(const Desktop&)              = delete;
    Desktop(Desktop&&)                              = delete;
    Desktop&                   operator=(Desktop&&) = delete;
    [[nodiscard]] Box&         root();
    [[nodiscard]] const Theme& theme() const;
    void                       set_theme(Theme theme);
    void                       cycle_theme();

    Window& window(std::string title, Size desired, WindowKind kind = WindowKind::kFloating);
    void    open(Window& window);
    void    close();
    [[nodiscard]] const Window* active() const;
    [[nodiscard]] const Widget* focused() const;
    bool                        focus(Widget& widget);
    void                        quit();

    /// A focused editor gets printable text before global single-key shortcuts.
    bool                 update(const Event& event);
    [[nodiscard]] Canvas frame() const;

private:
    struct Drag {
        Point anchor;
        Rect  original;
        Size  preferred;
        bool  centered;
        bool  resizing;
    };

    [[nodiscard]] std::vector<Widget*> order(Window* layer) const;
    [[nodiscard]] Widget*              current() const;
    [[nodiscard]] Widget*              hit(Window* layer, Point point) const;
    [[nodiscard]] Window*              layer_at(Point point) const;
    void                               activate(Window* layer);
    void                               traverse(bool backwards);
    void                               resize(Size size);
    void                               cancel_pointer();
    void                               drag(Point point);
    void                               pointer(Pointer event);
    void                               press(Window* layer, Pointer event);
    void                               key(Key key);

    Size                                 size_;
    Theme                                theme_{kLagoon};
    std::unique_ptr<Box>                 root_;
    std::vector<std::unique_ptr<Window>> windows_;
    std::vector<Window*>                 stack_;
    Window*                              active_{};
    Widget*                              root_focus_{};
    Widget*                              hovered_{};
    Widget*                              captured_{};
    std::optional<Drag>                  drag_;
    bool                                 running_{true};
};

}  // namespace cpptui
