#include <format>
#include <variant>

#include "cpptui/app.hpp"
#include "cpptui/canvas.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/theme.hpp"

namespace {
using namespace cpptui;

class KeyCounter {
public:
    explicit KeyCounter(Size size) : size_(size) {}

    bool update(const Event& event) {
        if (const auto* const kResize = std::get_if<Resize>(&event)) {
            size_ = kResize->size;
        }
        const auto* const kKey = std::get_if<Key>(&event);
        if (kKey != nullptr && *kKey == Key::kToggle) {
            ++count_;
        }
        return kKey == nullptr || *kKey != Key::kQuit;
    }

    [[nodiscard]] Canvas frame() const {
        constexpr Style kInk{.foreground = kLagoon.text, .background = kLagoon.paper};
        Canvas          line(size_, kInk);
        line.write({}, std::format("回车次数  {}", count_), kInk);
        line.write({.row = 1}, std::format("画布  {} 列 {} 行", size_.columns, size_.rows), kInk);
        line.write({.row = 2}, "按回车计数，Ctrl+C 退出", kInk);
        return line;
    }

private:
    Size     size_;
    unsigned count_{};
};
}  // namespace

int main(int argc, char** argv) {
    return cpptui::Run<KeyCounter>(argc, argv, {.columns = 32, .rows = 3});
}
