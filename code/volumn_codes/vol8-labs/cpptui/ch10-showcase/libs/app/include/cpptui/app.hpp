#pragma once

#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <optional>
#include <span>

#include "cpptui/canvas.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/renderer.hpp"
#include "cpptui/terminal.hpp"

namespace cpptui {

/// A view can also be driven entirely from tests without opening a terminal.
template <typename View>
concept Application = std::constructible_from<View, Size> &&
                      requires(View& view, const View& screen, const Event& input) {
                          { view.update(input) } -> std::same_as<bool>;
                          { screen.frame() } -> std::same_as<Canvas>;
                      };

namespace detail {

class Driver {
public:
    Driver(std::span<char* const> args, Size preview);
    [[nodiscard]] Size   size() const;
    bool                 present(Canvas frame);
    std::optional<Event> next(std::chrono::milliseconds interval);

private:
    std::optional<Terminal>               terminal_;
    Renderer                              renderer_;
    Size                                  size_;
    bool                                  plain_{};
    std::chrono::steady_clock::time_point deadline_;
    std::chrono::milliseconds             interval_{};
    bool                                  just_ticked_{};
};

template <typename View>
std::chrono::milliseconds Interval(const View& view) {
    if constexpr (requires { view.interval(); }) {
        return view.interval();
    }
    return {};
}

}  // namespace detail

/// Omitting interval() gives a blocking event loop. Animated views opt in to Tick events.
template <Application View>
int Run(int argc, char** argv, Size preview = {.columns = 88, .rows = 26}) try {
    detail::Driver driver(std::span(argv, static_cast<std::size_t>(argc)), preview);
    View           view(driver.size());
    while (driver.present(view.frame())) {
        const auto kInput = driver.next(detail::Interval(view));
        if (!kInput || !view.update(*kInput)) {
            break;
        }
    }
    return EXIT_SUCCESS;
} catch (const std::exception& error) {
    // Session teardown restores the cursor before printing the diagnostic.
    std::cerr << error.what() << '\n';
    return EXIT_FAILURE;
}

}  // namespace cpptui
