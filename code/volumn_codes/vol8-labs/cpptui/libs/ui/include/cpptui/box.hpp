#pragma once

#include <concepts>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "cpptui/canvas.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/painter.hpp"
#include "cpptui/widget.hpp"

namespace cpptui {

enum class Axis : std::uint8_t {
    kRow,
    kColumn,
};

/// Fixed tracks get their size before the remaining columns or rows are shared by weight.
struct Length {
    int                     cells{};
    int                     weight{};
    static constexpr Length fixed(int count) { return {.cells = count}; }
    static constexpr Length flex(int weight = 1) { return {.weight = weight}; }
};

class Box final : public Widget {
public:
    explicit Box(Axis axis = Axis::kColumn, int gap = 0);
    void padding(int horizontal, int vertical);
    void title(std::string text);
    void axis(Axis axis);

    /// The returned reference survives vector growth: only the unique_ptr moves.
    template <std::derived_from<Widget> Child, typename... Args>
    Child& add(Length length, Args&&... args) {
        auto  child  = std::make_unique<Child>(std::forward<Args>(args)...);
        auto& result = *child;
        append(length, std::move(child));
        return result;
    }

    void arrange(Rect bounds) override;
    void render(Canvas& canvas, const Scene& scene) const override;
    void collect(std::vector<Widget*>& order) override;
    void tick() override;

private:
    struct Entry {
        Length                  length;
        std::unique_ptr<Widget> node;
    };

    void append(Length length, std::unique_ptr<Widget> node);
    void paint(Painter& painter, const Look& look) const override;
    void reflow();

    Axis               axis_;
    int                gap_;
    int                horizontal_{};
    int                vertical_{};
    std::string        title_;
    std::vector<Entry> children_;
};

}  // namespace cpptui
