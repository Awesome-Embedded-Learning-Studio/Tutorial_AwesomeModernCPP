#pragma once

namespace cpptui {

/// Coordinates count terminal cells from the top left, starting at zero.
struct Point {
    int  column{};
    int  row{};
    bool operator==(const Point&) const = default;
};

struct Size {
    int  columns{};
    int  rows{};
    bool operator==(const Size&) const = default;
};

/// A screen rectangle includes its top and left edges but not the far edges.
struct Rect {
    int left{};
    int top{};
    int width{};
    int height{};

    bool               operator==(const Rect&) const = default;
    [[nodiscard]] bool empty() const;
    [[nodiscard]] bool contains(Point point) const;
    [[nodiscard]] Rect inset(int horizontal, int vertical) const;
};

}  // namespace cpptui
