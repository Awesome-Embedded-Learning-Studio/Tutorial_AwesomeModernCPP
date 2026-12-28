#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/painter.hpp"
#include "cpptui/widget.hpp"

namespace cpptui {

/// Single-line UTF-8 editor. Movement and selection never split a terminal glyph.
class TextField final : public Widget {
public:
    explicit TextField(std::string initial = {});
    [[nodiscard]] std::string_view text() const;
    void                           set_text(std::string text);
    void                           arrange(Rect bounds) override;
    bool                           input(const Event& event) override;

private:
    struct Slot {
        std::size_t byte;
        int         columns;
    };

    void                      paint(Painter& painter, const Look& look) const override;
    void                      rebuild(std::string source, std::size_t caret_byte);
    void                      replace_selection(std::string_view inserted);
    bool                      on_key(Key key);
    bool                      on_pointer(Pointer event);
    [[nodiscard]] std::size_t hit(int column) const;
    [[nodiscard]] std::size_t first_visible(int width, std::size_t preferred) const;

    std::string        text_;
    // One slot per glyph plus a final blank for the caret at end of line.
    std::vector<Slot>  slots_;
    std::size_t        caret_{};
    std::size_t        anchor_{};
    std::size_t        first_{};
    std::optional<int> drag_column_;
    bool               pending_joiner_{};
};

}  // namespace cpptui
