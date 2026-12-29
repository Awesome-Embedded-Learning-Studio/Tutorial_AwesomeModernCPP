#pragma once
#include "buttons.hpp"

namespace tui {
struct Editor {
    std::size_t anchor = 0, cursor = 0;
    bool        dragging = false;

    static std::size_t index(std::string_view s, int col) {
        auto length = s.size();
        while (!s.empty() && col > 0)
            col -= next_glyph(s).width;
        return length - s.size();
    }

    void replace(std::string& s, std::string_view text) {
        auto        first = std::min(cursor, anchor);
        auto        last  = std::max(cursor, anchor);
        std::string next  = s.substr(0, first) + std::string(text) + s.substr(last);
        if (width(next) > 27 || next.size() > 128)
            return;
        s      = std::move(next);
        cursor = anchor = first + text.size();
    }

    bool input(std::string& s, const Event& e) {
        if (e.kind == Event::resize)
            dragging = false;
        if (e.kind == Event::pointer) {
            auto m = e.mouse;
            if (m.action == Pointer::down && Rect{2, 4, 28, 1}.contains(m.x, m.y)) {
                anchor   = index(s, m.x - 2);
                dragging = true;
            }
            if (!dragging)
                return false;
            cursor = index(s, m.x - 2);
            if (m.action == Pointer::up)
                dragging = false;
            return true;
        }
        if (e.kind != Event::key)
            return false;
        if (e.text == "\x7f" || e.text == "\b") {
            if (cursor == anchor && cursor > 0) {
                auto before = std::string_view(s).substr(0, cursor);
                while (!before.empty()) {
                    anchor = cursor - before.size();
                    next_glyph(before);
                }
            }
            replace(s, "");
        } else if (e.text == "\x1b[H")
            cursor = anchor = 0;
        else if (e.text == "\x1b[F")
            cursor = anchor = s.size();
        else if (e.text == "\x01") {
            anchor = 0;
            cursor = s.size();
        } else if (!e.text.empty() && static_cast<unsigned char>(e.text[0]) >= 32)
            replace(s, e.text);
        else
            return false;
        return true;
    }

    void paint(Canvas& c, std::string_view s) const {
        c.put(2, 4, std::string(28, ' '));
        int  x      = 2;
        auto length = s.size();
        while (!s.empty()) {
            auto i  = length - s.size();
            bool on = cursor == anchor
                          ? i == cursor
                          : i >= std::min(anchor, cursor) && i < std::max(anchor, cursor);
            auto g  = next_glyph(s);
            c.put(x, 4, g.text, on ? 7 : 0);
            x += g.width;
        }
        if (cursor == anchor && cursor == length)
            c.put(x, 4, "_", 7);
    }
};
}  // namespace tui
