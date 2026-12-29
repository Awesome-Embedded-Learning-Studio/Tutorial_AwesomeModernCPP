#include "cpptui/splitter.hpp"

#include <algorithm>
#include <stdexcept>

#include "cpptui/event.hpp"

namespace cpptui {

Splitter::Splitter(int preferred) : preferred_(preferred) {}

void Splitter::arrange(Track track) {
    if (track.left > track.right || track.first_row > track.past_row) {
        throw std::invalid_argument("Inverted splitter track");
    }
    cancel();
    track_ = track;
}

int Splitter::column() const {
    // Keep the preferred column when a temporarily narrow window forces a smaller panel.
    return std::clamp(preferred_, track_.left, track_.right);
}

bool Splitter::dragging() const {
    return origin_.has_value();
}

bool Splitter::handle(Pointer pointer) {
    const auto kPoint = pointer.position;
    if (pointer.action == PointerAction::kPress) {
        // A new press recovers if the terminal lost the previous release outside its window.
        cancel();
        if (kPoint.column != column() || kPoint.row < track_.first_row ||
            kPoint.row >= track_.past_row) {
            return false;
        }
        origin_ = preferred_;
        return true;
    }
    if (!dragging() ||
        (pointer.action != PointerAction::kMove && pointer.action != PointerAction::kRelease)) {
        return false;
    }
    move_to(kPoint.column);
    if (pointer.action == PointerAction::kRelease) {
        origin_.reset();
    }
    return true;
}

void Splitter::move_to(int column) {
    preferred_ = std::clamp(column, track_.left, track_.right);
}

void Splitter::cancel() {
    if (origin_) {
        preferred_ = *origin_;
        origin_.reset();
    }
}

}  // namespace cpptui
