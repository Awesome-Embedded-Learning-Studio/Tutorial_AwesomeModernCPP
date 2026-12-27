#pragma once

#include <memory>
#include <vector>

#include "cpptui/box.hpp"
#include "cpptui/canvas.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/theme.hpp"
#include "cpptui/widget.hpp"

namespace cpptui {

// This version has a single focus ring. Windows introduce additional rings in CP16.
class Desktop {
public:
    explicit Desktop(Size size);
    virtual ~Desktop()                 = default;
    Desktop(const Desktop&)            = delete;
    Desktop& operator=(const Desktop&) = delete;
    Desktop(Desktop&&)                 = delete;
    Desktop& operator=(Desktop&&)      = delete;

    [[nodiscard]] Box&          root();
    [[nodiscard]] const Widget* focused() const;
    bool                        update(const Event& event);
    [[nodiscard]] Canvas        frame() const;

private:
    void                               resize(Size size);
    void                               traverse(bool backwards);
    [[nodiscard]] std::vector<Widget*> order() const;
    [[nodiscard]] Widget*              current() const;

    Size                 size_;
    std::unique_ptr<Box> root_;
    Widget*              root_focus_{};
};

}  // namespace cpptui
