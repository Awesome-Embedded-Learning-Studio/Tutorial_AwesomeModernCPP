#include "cpptui/table.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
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

std::vector<Row> as_rows(std::vector<std::string> items) {
    std::vector<Row> rows;
    rows.reserve(items.size());
    for (auto& item : items) {
        rows.emplace_back().push_back(std::move(item));
    }
    return rows;
}

std::string_view fit(std::string_view text, int width) {
    auto remaining = text;
    while (!remaining.empty()) {
        const auto kPrefix = text.size() - remaining.size();
        width -= NextGlyph(remaining).columns;
        if (width < 0) {
            return text.substr(0, kPrefix);
        }
    }
    return text;
}

int proportion(int value, int source, int target) {
    return source <= 0 ? 0 : static_cast<int>((static_cast<std::int64_t>(value) * target) / source);
}

}  // namespace

Table::Table(std::vector<Column> columns, std::vector<Row> rows) {
    if (columns.empty()) {
        throw std::invalid_argument("A table needs columns");
    }
    for (auto& column : columns) {
        widths_.push_back(std::max(0, column.width));
        headings_.push_back(std::move(column.title));
    }
    replace(std::move(rows));
}

void Table::replace(std::vector<Row> rows) {
    if (rows.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()) ||
        std::ranges::any_of(rows,
                            [this](const Row& row) { return row.size() != widths_.size(); })) {
        throw std::invalid_argument("Table rows must fit the declared columns");
    }
    rows_ = std::move(rows);
    grab_.reset();
    select(selected());
}

std::size_t Table::selected() const {
    return static_cast<std::size_t>(current_);
}

std::size_t Table::first_visible() const {
    return static_cast<std::size_t>(first_);
}

const Row* Table::selection() const {
    return rows_.empty() ? nullptr : &rows_[selected()];
}

void Table::select(std::size_t index) {
    current_ = rows_.empty() ? 0 : static_cast<int>(std::min(index, rows_.size() - 1));
    reveal();
}

void Table::arrange(Rect bounds) {
    Widget::arrange(bounds);
    grab_.reset();
    reveal();
}

int Table::header_rows() const {
    return headings_.size() == 1 && headings_.front().empty() ? 0 : 1;
}

int Table::capacity() const {
    return std::max(0, bounds().height - header_rows());
}

int Table::last_top() const {
    return std::max(0, static_cast<int>(rows_.size()) - capacity());
}

Table::Scrollbar Table::scrollbar() const {
    const int kRows = capacity();
    if (last_top() == 0 || kRows == 0) {
        return {};
    }
    const int kThumb  = std::max(1, proportion(kRows, static_cast<int>(rows_.size()), kRows));
    const int kTravel = kRows - kThumb;
    return {.thumb = kThumb, .travel = kTravel, .offset = proportion(first_, last_top(), kTravel)};
}

void Table::reveal() {
    const int kPage = std::max(1, capacity());
    first_ = std::clamp(first_, std::max(0, current_ - kPage + 1), std::min(current_, last_top()));
}

bool Table::key(Key key) {
    const int kEnd  = static_cast<int>(rows_.size()) - 1;
    const int kStep = std::max(1, capacity() - 1);
    switch (key) {
    case Key::kUp:
        current_ = std::max(0, current_ - 1);
        break;
    case Key::kDown:
        current_ = std::min(kEnd, current_ + 1);
        break;
    case Key::kPageUp:
        current_ = std::max(0, current_ - kStep);
        break;
    case Key::kPageDown:
        current_ += std::min(kStep, kEnd - current_);
        break;
    case Key::kHome:
        current_ = 0;
        break;
    case Key::kEnd:
        current_ = kEnd;
        break;
    case Key::kCancel:
        grab_.reset();
        return false;
    default:
        return false;
    }
    reveal();
    return true;
}

bool Table::pointer(Pointer event) {
    if (event.action == PointerAction::kScrollDown || event.action == PointerAction::kScrollUp) {
        first_ =
            std::clamp(first_ + (event.action == PointerAction::kScrollUp ? -1 : 1), 0, last_top());
        return true;
    }
    const auto kBar = scrollbar();
    const int  kRow = event.position.row - bounds().top - header_rows();
    if (event.action == PointerAction::kPress && kRow >= 0 && kRow < capacity()) {
        if (kBar.thumb > 0 && event.position.column == bounds().left + bounds().width - 1) {
            const bool kOnThumb = kRow >= kBar.offset && kRow < kBar.offset + kBar.thumb;
            grab_               = kOnThumb ? kRow - kBar.offset : kBar.thumb / 2;
        } else {
            if (first_ + kRow < static_cast<int>(rows_.size())) {
                current_ = first_ + kRow;
            }
            return true;
        }
    }
    if (!grab_) {
        return false;
    }
    const int kAt = std::clamp(kRow - *grab_, 0, kBar.travel);
    if (kAt != kBar.offset) {
        // Invert the rounded-down thumb position by rounding the row number up.
        first_ = last_top() - proportion(kBar.travel - kAt, kBar.travel, last_top());
    }
    if (event.action == PointerAction::kRelease) {
        grab_.reset();
    }
    return true;
}

bool Table::input(const Event& event) {
    if (rows_.empty() || capacity() == 0) {
        return false;
    }
    if (const auto* const kKey = std::get_if<Key>(&event)) {
        return key(*kKey);
    }
    if (const auto* const kPointer = std::get_if<Pointer>(&event)) {
        return pointer(*kPointer);
    }
    return false;
}

void Table::paint_row(Painter& painter, int row, const Row& fields, Style style) const {
    painter.line(row, style);
    constexpr int kInset   = 1;
    int           spare    = std::max(0, painter.width() - (2 * kInset));
    int           flexible = 0;
    for (const int kWidth : widths_) {
        spare = std::max(0, spare - kWidth);
        if (kWidth == 0) {
            ++flexible;
        }
    }
    int column = kInset;
    for (std::size_t i = 0; i < widths_.size() && column < painter.width() - kInset; ++i) {
        int width = widths_[i];
        if (width == 0) {
            width = flexible > 1 ? spare / flexible : spare;
            spare -= width;
            --flexible;
        }
        width          = std::min(width, painter.width() - kInset - column);
        const int kGap = i + 1 == widths_.size() ? 0 : 1;
        painter.text(column, row, fit(fields[i], width - kGap), style);
        column += width;
    }
}

void Table::paint(Painter& painter, const Look& look) const {
    const auto& theme = look.theme;
    const Style kNormal{.foreground = theme.text, .background = theme.paper};
    const Style kHead{.foreground = theme.muted, .background = theme.panel};
    if (header_rows() > 0) {
        paint_row(painter, 0, headings_, kHead);
    }
    const auto kBar     = scrollbar();
    const int  kVisible = std::min(capacity(), static_cast<int>(rows_.size()) - first_);
    for (int row = 0; row < kVisible; ++row) {
        const int  kIndex    = first_ + row;
        const int  kTop      = row + header_rows();
        const bool kSelected = kIndex == current_;
        paint_row(painter, kTop, rows_[static_cast<std::size_t>(kIndex)],
                  kSelected ? look.ink() : kNormal);
        if (kSelected) {
            painter.text(0, kTop, "▌", look.ink());
        }
        if (kBar.thumb != 0) {
            const bool  kThumb = row >= kBar.offset && row < kBar.offset + kBar.thumb;
            const Style kTrack{
                .foreground = kThumb ? theme.accent() : theme.divider,
                .background = theme.paper,
            };
            painter.text(painter.width() - 1, kTop, kThumb ? "▐" : "│", kTrack);
        }
    }
}

ListView::ListView(std::vector<std::string> items) : Table({Column{}}, as_rows(std::move(items))) {}

std::string_view ListView::value() const {
    const auto* const kRow = selection();
    return kRow ? std::string_view(kRow->front()) : std::string_view{};
}

}  // namespace cpptui
