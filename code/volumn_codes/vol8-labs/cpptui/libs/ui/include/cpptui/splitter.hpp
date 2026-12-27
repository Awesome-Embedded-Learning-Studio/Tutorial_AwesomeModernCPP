#pragma once

#include <optional>

#include "cpptui/event.hpp"

namespace cpptui {

/// Both drawing and hit testing use the same half-open range of rows.
struct Track {
    int left{};
    int right{};  ///< Last legal column, inclusive.
    int first_row{};
    int past_row{};
};

class Splitter {
public:
    explicit Splitter(int preferred);

    void               arrange(Track track);
    [[nodiscard]] int  column() const;
    [[nodiscard]] bool dragging() const;
    /// Return true when this event belongs to the splitter, even outside the track.
    bool               handle(Pointer pointer);
    void               move_to(int column);
    void               cancel();

private:
    Track              track_;
    int                preferred_;
    std::optional<int> origin_;
};

}  // namespace cpptui
