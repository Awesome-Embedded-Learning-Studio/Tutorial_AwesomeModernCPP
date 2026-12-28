#pragma once
#include "buttons.hpp"

namespace tui {
struct Painter {
    Canvas& canvas;
    Rect    area;
    void    centered(int line, std::string_view text, int ink = 0) {
        if (line < 0 || line >= area.h || area.w <= 0)
            return;
        auto used = width(text);
        int  pad  = used < static_cast<std::size_t>(area.w) ? (area.w - int(used)) / 2 : 0;
        canvas.put(area.x + pad, area.y + line, text, ink, area.w - pad);
    }
};
}  // namespace tui
