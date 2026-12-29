#pragma once

#include <array>
#include <cstddef>

#include "cpptui/canvas.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/splitter.hpp"
#include "waveform.hpp"

namespace cpptui::demo {

/// This view can run without a terminal. Only the entry point owns I/O.
class Scope {
public:
    explicit Scope(Size size);
    [[nodiscard]] Canvas frame() const;
    /// False requests termination of the event loop.
    bool                 update(const Event& event);

private:
    void              arrange(Size size);
    bool              handle(Key key);
    bool              handle(Pointer pointer);
    bool              handle(Resize resize);
    bool              handle(const TextInput& input);
    bool              handle(Tick tick);
    [[nodiscard]] int row_start(std::size_t index) const;
    void              draw_channel(Canvas& canvas, std::size_t index) const;
    void              draw_chrome(Canvas& canvas) const;

    Splitter                           splitter_;
    Size                               size_;
    std::array<bool, kChannels.size()> enabled_{};
    std::size_t                        focus_{};
    std::size_t                        theme_{};
};

}  // namespace cpptui::demo
