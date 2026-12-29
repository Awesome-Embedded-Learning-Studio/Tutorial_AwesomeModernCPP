#pragma once
#include <stdexcept>
#include <utility>
#include <vector>

#include "text.hpp"

namespace tui {
struct Cell {
    std::string text                          = " ";
    int         width                         = 1;
    int         ink                           = 0;
    bool        operator==(const Cell&) const = default;
};

class Canvas {
    int               cols_, rows_;
    std::vector<Cell> cells_;

    void erase(std::size_t i) {
        if (cells_[i].width == 0)
            --i;
        if (cells_[i].width == 2)
            cells_[i + 1] = {};
        cells_[i] = {};
    }

public:
    Canvas(int cols, int rows) : cols_(cols), rows_(rows) {
        if (cols < 1 || rows < 1 || cols > 512 || rows > 512)
            throw std::invalid_argument("canvas dimensions");
        cells_.resize(cols * rows);
    }

    int         cols() const { return cols_; }
    int         rows() const { return rows_; }
    const Cell& at(int x, int y) const {
        if (x < 0 || y < 0 || x >= cols_ || y >= rows_)
            throw std::out_of_range("canvas position");
        return cells_[y * cols_ + x];
    }

    void put(int x, int y, std::string_view s, int ink = 0, int room = 512) {
        if (x < 0 || y < 0 || y >= rows_)
            return;
        while (x < cols_ && !s.empty() && room > 0) {
            auto glyph = next_glyph(s);
            if (glyph.width > room || x + glyph.width > cols_)
                break;
            const auto i = y * cols_ + x;
            erase(i);
            if (glyph.width == 2) {
                erase(i + 1);
                cells_[i + 1] = {"", 0, ink};
            }
            cells_[i] = {std::move(glyph.text), glyph.width, ink};
            x += glyph.width;
            room -= glyph.width;
        }
    }

    std::string plain() const {
        std::string result;
        for (int y = 0; y < rows_; ++y) {
            for (int x = 0; x < cols_; ++x)
                result += at(x, y).text;
            result += '\n';
        }
        return result;
    }
};
}  // namespace tui
