#include "cpptui/text_field.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "cpptui/canvas.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/painter.hpp"
#include "cpptui/text.hpp"
#include "cpptui/widget.hpp"

namespace cpptui {
namespace {

constexpr std::string_view kJoiner = "\u200D";

}  // namespace

TextField::TextField(std::string initial) {
    set_text(std::move(initial));
}

std::string_view TextField::text() const {
    return text_;
}

void TextField::set_text(std::string text) {
    drag_column_.reset();
    pending_joiner_ = false;
    const auto kEnd = text.size();
    rebuild(std::move(text), kEnd);
}

// An edit can merge both neighbours into one glyph. Re-scan this short line and place
// the caret at the first boundary after the insertion, even if bad bytes were replaced.
void TextField::rebuild(std::string source, std::size_t caret_byte) {
    std::string       repaired;
    std::vector<Slot> slots;
    std::string_view  remaining = source;
    std::size_t       caret     = 0;
    while (!remaining.empty()) {
        const auto kStart = source.size() - remaining.size();
        if (kStart < caret_byte) {
            ++caret;
        }
        const auto kBefore = remaining;
        const auto kGlyph  = NextGlyph(remaining);
        // Reuse the original string unless NextGlyph substituted an unsafe character.
        const auto kByte   = repaired.empty() ? kStart : repaired.size();
        slots.push_back({.byte = kByte, .columns = kGlyph.columns});
        if (!repaired.empty()) {
            repaired += kGlyph.text;
        } else if (!kBefore.starts_with(kGlyph.text)) {
            repaired = source.substr(0, kStart) + kGlyph.text;
        }
    }
    if (!repaired.empty()) {
        source = std::move(repaired);
    }
    slots.push_back({.byte = source.size(), .columns = kNarrowColumns});
    text_   = std::move(source);
    slots_  = std::move(slots);
    caret_  = caret;
    anchor_ = caret;
    first_  = first_visible(bounds().width, 0);
}

void TextField::replace_selection(std::string_view inserted) {
    const auto kBegin  = slots_[std::min(anchor_, caret_)].byte;
    const auto kEnd    = slots_[std::max(anchor_, caret_)].byte;
    auto       changed = text_;
    changed.replace(kBegin, kEnd - kBegin, inserted);
    rebuild(std::move(changed), kBegin + inserted.size());
}

bool TextField::on_key(Key key) {
    const auto kEnd = slots_.size() - 1;
    switch (key) {
    case Key::kHome:
        caret_ = 0;
        break;
    case Key::kEnd:
        caret_ = kEnd;
        break;
    case Key::kLeft:
        if (anchor_ != caret_) {
            caret_ = std::min(anchor_, caret_);
        } else if (caret_ > 0) {
            --caret_;
        }
        break;
    case Key::kRight:
        caret_ = anchor_ != caret_ ? std::max(anchor_, caret_) : std::min(caret_ + 1, kEnd);
        break;
    case Key::kBackspace:
    case Key::kDelete:
        if (anchor_ == caret_) {
            if (key == Key::kBackspace && anchor_ > 0) {
                --anchor_;
            } else if (key == Key::kDelete && anchor_ < kEnd) {
                ++anchor_;
            }
        }
        if (anchor_ != caret_) {
            replace_selection({});
        }
        break;
    case Key::kCancel:
        if (!drag_column_) {
            return false;
        }
        caret_ = anchor_;
        break;
    default:
        return false;
    }
    anchor_ = caret_;
    drag_column_.reset();
    pending_joiner_ = false;
    return true;
}

void TextField::arrange(Rect bounds) {
    const auto kPreferred = bounds.width == this->bounds().width ? first_ : 0;
    Widget::arrange(bounds);
    first_ = first_visible(bounds.width, kPreferred);
}

// During a drag the left edge must stay still while the caret fits. After a resize
// or edit, prefer the start of the line to reclaim any newly available space.
std::size_t TextField::first_visible(int width, std::size_t preferred) const {
    if (width <= 0) {
        return 0;
    }
    auto first = caret_;
    int  space = width - slots_[caret_].columns;
    while (first > preferred && slots_[first - 1].columns <= space) {
        --first;
        space -= slots_[first].columns;
    }
    return first;
}

std::size_t TextField::hit(int column) const {
    auto offset = static_cast<long long>(column) - bounds().left;
    if (offset < 0) {
        return 0;
    }
    if (offset >= bounds().width) {
        return slots_.size() - 1;
    }
    auto index = first_;
    while (offset > 0 && index + 1 < slots_.size()) {
        offset -= slots_[index].columns;
        ++index;
    }
    return index;
}

bool TextField::on_pointer(Pointer event) {
    const int kColumn = event.position.column;
    if (event.action == PointerAction::kPress && bounds().contains(event.position)) {
        drag_column_    = kColumn;
        pending_joiner_ = false;
        caret_          = hit(kColumn);
        anchor_         = caret_;
        return true;
    }
    if (!drag_column_ ||
        (event.action != PointerAction::kMove && event.action != PointerAction::kRelease)) {
        return false;
    }
    // A stationary release must not extend the selection after horizontal scrolling.
    if (*drag_column_ != kColumn) {
        caret_       = hit(kColumn);
        drag_column_ = kColumn;
    }
    if (event.action == PointerAction::kRelease) {
        drag_column_.reset();
    }
    return true;
}

bool TextField::input(const Event& event) {
    if (!enabled()) {
        return false;
    }
    if (const auto* const kInput = std::get_if<TextInput>(&event)) {
        drag_column_.reset();
        // A terminal sends one code point per event. Hold a trailing ZWJ until its
        // right neighbour arrives, otherwise NextGlyph would replace it as an orphan.
        auto inserted = kInput->text;
        if (pending_joiner_) {
            inserted.insert(0, kJoiner);
        }
        pending_joiner_ = inserted.ends_with(kJoiner);
        if (pending_joiner_) {
            inserted.resize(inserted.size() - kJoiner.size());
        }
        if (!inserted.empty()) {
            replace_selection(inserted);
        }
        return true;
    }
    const auto* const kKey     = std::get_if<Key>(&event);
    const auto* const kPointer = std::get_if<Pointer>(&event);
    if ((kKey && on_key(*kKey)) || (kPointer && on_pointer(*kPointer))) {
        first_ = first_visible(bounds().width, first_);
        return true;
    }
    return false;
}

void TextField::paint(Painter& painter, const Look& look) const {
    const int   kRow     = painter.height() / 2;
    const bool  kFocused = look.enabled && look.focused;
    const Style kNormal =
        kFocused ? Style{.foreground = look.theme.text, .background = look.theme.selected}
                 : look.ink();
    const Style kCaret{.foreground = look.theme.paper, .background = look.theme.warm()};
    const Style kSelection{.foreground = look.theme.paper, .background = look.theme.accent()};
    painter.line(kRow, kNormal);
    int column = 0;
    for (auto i = first_visible(painter.width(), first_);
         i < slots_.size() && column < painter.width(); ++i) {
        const bool kCaretHere = kFocused && i == caret_;
        const bool kSelected =
            kFocused && i >= std::min(caret_, anchor_) && i < std::max(caret_, anchor_);
        if (i + 1 == slots_.size() || slots_[i].columns > painter.width() - column) {
            if (kCaretHere) {
                painter.text(column, kRow, " ", kCaret);
            }
            break;
        }
        const auto kGlyph = text().substr(slots_[i].byte, slots_[i + 1].byte - slots_[i].byte);
        const auto kStyle = kSelected ? kSelection : kNormal;
        painter.text(column, kRow, kGlyph, kCaretHere ? kCaret : kStyle);
        column += slots_[i].columns;
    }
}

}  // namespace cpptui
