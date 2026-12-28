#pragma once
#include <format>
#include <optional>

#include "canvas.hpp"

namespace tui {
class Renderer {
    std::optional<Canvas> previous_;

public:
    std::string draw(Canvas now) {
        bool full =
            !previous_ || previous_->cols() != now.cols() || previous_->rows() != now.rows();
        std::string out = full ? "\x1b[2J" : "";
        for (int y = 0; y < now.rows(); ++y) {
            for (int x = 0; x < now.cols(); ++x) {
                const auto& cell = now.at(x, y);
                if (cell.width == 0)
                    continue;
                if (!full && cell == previous_->at(x, y))
                    continue;
                out += std::format("\x1b[{};{}H\x1b[{}m", y + 1, x + 1, cell.ink);
                out += cell.text;
            }
        }
        previous_ = std::move(now);
        if (!out.empty())
            out += "\x1b[0m";
        return out;
    }
};
}  // namespace tui
