#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#include "cpptui/geometry.hpp"

namespace cpptui {

/// Packed as 0xRRGGBB. The terminal encoder is the only consumer of individual channels.
using Color = std::uint32_t;

struct Style {
    Color foreground{};
    Color background{};
    bool  operator==(const Style&) const = default;
};

struct Cell {
    std::string text{" "};
    Style       style;
    int         columns{1};  ///< Zero marks the continuation of the wide glyph to the left.
    bool        operator==(const Cell&) const = default;
};

class Canvas {
public:
    explicit Canvas(Size size, Style paper = {});

    [[nodiscard]] Size        size() const;
    [[nodiscard]] const Cell& at(Point point) const;

    /// Reset entire rows in [first, past) without decoding a string of blanks.
    void clear_rows(int first, int past, Style style);

    /// Clip the line at whole glyphs. The budget is in columns, not UTF-8 bytes.
    void                      write(Point start, std::string_view text, Style style,
                                    int budget = std::numeric_limits<int>::max());
    [[nodiscard]] std::string plain_text() const;

private:
    [[nodiscard]] std::size_t index(Point point) const;
    void                      erase_glyph(std::size_t offset);

    Size              size_;
    std::vector<Cell> cells_;
};

}  // namespace cpptui
