#pragma once
#include "../base/canvas.hpp"

namespace tui {
class Dots {
    Canvas&                    canvas_;
    int                        x_, y_, w_, h_;
    std::vector<unsigned char> masks_;

public:
    Dots(Canvas& c, int x, int y, int w, int h) : canvas_(c), x_(x), y_(y), w_(w), h_(h) {
        if (w < 1 || h < 1 || x < 0 || y < 0 || x > c.cols() - w || y > c.rows() - h)
            throw std::invalid_argument("plot area");
        masks_.resize(w * h);
    }
    int  width() const { return w_ * 2; }
    int  height() const { return h_ * 4; }
    void point(int x, int y) {
        if (x < 0 || y < 0 || x >= width() || y >= height())
            return;
        constexpr int bits[4][2] = {{0, 3}, {1, 4}, {2, 5}, {6, 7}};
        auto&         mask       = masks_[(y / 4) * w_ + x / 2];
        mask |= 1U << bits[y % 4][x % 2];
        unsigned    u = 0x2800 + mask;
        std::string text{char(0xe0 | (u >> 12)), char(0x80 | ((u >> 6) & 63)),
                         char(0x80 | (u & 63))};
        canvas_.put(x_ + x / 2, y_ + y / 4, text, 36);
    }
};
}  // namespace tui
