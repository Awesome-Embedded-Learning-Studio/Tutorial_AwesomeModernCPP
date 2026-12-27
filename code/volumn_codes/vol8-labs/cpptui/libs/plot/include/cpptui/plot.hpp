#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "cpptui/canvas.hpp"
#include "cpptui/geometry.hpp"

namespace cpptui::plot {

/// 量程两端分别对应 0 和 1。量程必须递增，跨度必须有限。
struct Scale {
    double low{};
    double high{1.0};

    [[nodiscard]] double fraction(double value) const;
};

/// 一格保存八个点。构造和 draw 使用终端格，pixel 和 line 使用局部点坐标。
/// 原点都在左上角，向右、向下为正。多次落在同一格的点会合并。
class Braille {
public:
    explicit Braille(Size cells);
    [[nodiscard]] Size resolution() const;

    void pixel(Point dot);
    void line(Point first, Point last);

    /// 从左到右均匀分布，单个样本放在最右端。越界值限幅，非有限值断线。
    void trace(std::span<const double> samples, Scale scale);

    /// 只覆盖有点的格子，可以先在画布上画网格和刻度。
    void draw(Canvas& canvas, Point origin, Style ink) const;

private:
    Size                      cells_;
    std::vector<std::uint8_t> masks_;
};

/// 从 origin 开始直接写入画布。方块字符能表示八分之一格的高度或宽度。
class Blocks {
public:
    Blocks(Canvas& canvas, Point origin, Style ink);

    /// 水平进度条，fraction 限制在 [0, 1]，未填满的部分显示背景色。
    void gauge(int columns, double fraction) const;

    /// 每列一个样本。趋势图占一行，最小值仍有一格的八分之一高。
    void sparkline(std::span<const double> samples, Scale scale) const;

    /// 每列一个样本，从底部向上填充。量程下限对应空柱，缺失值也留空。
    void bars(std::span<const double> samples, Scale scale, int rows) const;

private:
    Canvas& canvas_;
    Point   origin_;
    Style   ink_;
};

}  // namespace cpptui::plot
