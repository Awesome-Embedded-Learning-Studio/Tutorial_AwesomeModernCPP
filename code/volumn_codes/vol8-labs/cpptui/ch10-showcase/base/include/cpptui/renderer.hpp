#pragma once

#include <optional>
#include <string>

#include "cpptui/canvas.hpp"

namespace cpptui {

/// Retain the last frame, independently of how the terminal receives bytes.
class Renderer {
public:
    [[nodiscard]] std::string render(Canvas frame);

private:
    std::optional<Canvas> previous_;
};

}  // namespace cpptui
