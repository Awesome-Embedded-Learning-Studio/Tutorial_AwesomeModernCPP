#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "cpptui/canvas.hpp"
#include "cpptui/painter.hpp"
#include "cpptui/widget.hpp"

namespace cpptui {

struct Swatch {
    char  symbol{};
    Color color{};
};

/// A space in the pixel map uses the current theme's background. Other symbols need a swatch.
class Sprite final : public Widget {
public:
    Sprite(std::span<const std::string_view> rows, std::span<const Swatch> palette);

private:
    void                              paint(Painter& painter, const Look& look) const override;
    [[nodiscard]] Color               pixel(int column, int row, Color paper) const;
    int                               width_{};
    int                               height_{};
    std::vector<std::optional<Color>> pixels_;
};

/// A non-interactive activity indicator. Tick advances it without sleeping in paint().
class Spinner final : public Widget {
public:
    explicit Spinner(std::string message);
    void tick() override;
    void set_message(std::string message);
    void set_running(bool running);

private:
    void        paint(Painter& painter, const Look& look) const override;
    std::string message_;
    std::size_t frame_{};
    bool        running_{true};
};

}  // namespace cpptui
