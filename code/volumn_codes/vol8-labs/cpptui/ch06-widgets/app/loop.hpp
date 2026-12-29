#pragma once
#include <poll.h>

#include <algorithm>
#include <chrono>
#include <sys/ioctl.h>

#include "../base/paint.hpp"
#include "../terminal/decoder.hpp"
#include "../terminal/pointer.hpp"
#include "../terminal/session.hpp"

namespace tui {
struct Size {
    int  cols, rows;
    bool operator==(const Size&) const = default;
};

inline Size screen() {
    winsize w{};
    if (ioctl(1, TIOCGWINSZ, &w) != 0)
        return {1, 1};
    return {std::clamp<int>(w.ws_col, 1, 512), std::clamp<int>(w.ws_row, 1, 512)};
}

struct Event {
    enum Kind {
        key,
        pointer,
        tick,
        resize
    } kind;
    std::string text{};
    Pointer     mouse{};
};

template <class View>
int interact(View& view) {
    using Clock = std::chrono::steady_clock;
    using namespace std::chrono_literals;
    auto session = Session::open();
    if (!session) {
        std::cerr << session.error() << '\n';
        return 1;
    }
    MouseMode mouse;
    Decoder   decoder;
    Renderer  renderer;
    Size      size   = screen();
    auto      period = view.interval();
    auto      due    = Clock::now() + period;
    auto      expire = Clock::time_point::max();
    bool      dirty  = true;
    for (;;) {
        if (dirty) {
            std::cout << renderer.draw(view.frame(size)) << std::flush;
            if (!std::cout)
                return 1;
            dirty = false;
        }
        if (period != view.interval()) {
            period = view.interval();
            due    = Clock::now() + period;
        }
        auto wake = std::min(Clock::now() + 100ms, expire);
        if (period > 0ms)
            wake = std::min(wake, due);
        int ms = std::max(
            0, int(std::chrono::ceil<std::chrono::milliseconds>(wake - Clock::now()).count()));
        pollfd input{0, POLLIN, 0};
        int    ready = poll(&input, 1, ms);
        if (ready < 0 && errno == EINTR)
            continue;
        if (ready < 0)
            return 1;
        if (ready > 0) {
            char buf[256];
            auto count = read(0, buf, sizeof buf);
            if (count <= 0)
                return count < 0 ? 1 : 0;
            decoder.push({buf, static_cast<std::size_t>(count)});
            expire = Clock::now() + 50ms;
        }
        if (auto next = screen(); next != size) {
            size = next;
            view.update(Event{Event::resize}, size);
            dirty = true;
        }
        while (auto part = decoder.pop(Clock::now() >= expire)) {
            if (*part == "\x03")
                return 0;
            auto  p = pointer(*part);
            Event e = p ? Event{Event::pointer, {}, *p} : Event{Event::key, *part};
            if (!view.update(e, size))
                return 0;
            dirty = true;
        }
        if (!decoder.pending())
            expire = Clock::time_point::max();
        if (period > 0ms && period == view.interval() && Clock::now() >= due) {
            if (!view.update(Event{Event::tick}, size))
                return 0;
            due   = Clock::now() + period;
            dirty = true;
        }
    }
}
}  // namespace tui
