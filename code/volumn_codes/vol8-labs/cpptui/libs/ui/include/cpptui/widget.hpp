#pragma once

#include <vector>

#include "cpptui/canvas.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/painter.hpp"
#include "cpptui/theme.hpp"

namespace cpptui {

class Widget;

/// Ownership stays in the tree. These observers are valid for one paint pass.
struct Scene {
    const Theme&  theme;
    const Widget* focus{};
    const Widget* hover{};
    const Widget* pressed{};
    bool          enabled{true};
};

struct Look {
    const Theme& theme;
    bool         focused{};
    bool         hovered{};
    bool         pressed{};
    bool         enabled{};

    [[nodiscard]] Style ink() const;
};

/// Nodes have stable addresses. A Box owns its children until the tree is destroyed.
class Widget {
public:
    virtual ~Widget()                = default;
    Widget(const Widget&)            = delete;
    Widget& operator=(const Widget&) = delete;
    Widget(Widget&&)                 = delete;
    Widget& operator=(Widget&&)      = delete;

    [[nodiscard]] Rect bounds() const;
    [[nodiscard]] bool enabled() const;
    void               enable(bool enabled);

    virtual void arrange(Rect bounds);
    virtual void collect(std::vector<Widget*>& order);
    virtual void render(Canvas& canvas, const Scene& scene) const;
    /// Pointer coordinates are absolute. A handled press captures until release or cancellation.
    virtual bool input(const Event& event);
    /// Only the application decides whether its event loop needs a clock.
    virtual void tick();

protected:
    explicit Widget(bool interactive = true);

private:
    virtual void paint(Painter& painter, const Look& look) const = 0;

    Rect bounds_;
    bool interactive_;
    bool enabled_{true};
};

}  // namespace cpptui
