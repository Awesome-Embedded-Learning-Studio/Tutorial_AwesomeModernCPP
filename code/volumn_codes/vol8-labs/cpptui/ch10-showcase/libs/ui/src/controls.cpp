#include "cpptui/controls.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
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
#include "cpptui/widget.hpp"

namespace cpptui {
namespace {

constexpr int kPercentMax = 100;

bool activated(const Event& event, Rect bounds) {
    if (const auto* const kKey = std::get_if<Key>(&event)) {
        return *kKey == Key::kToggle;
    }
    if (const auto* const kText = std::get_if<TextInput>(&event)) {
        return kText->text == " ";
    }
    const auto* const kPointer = std::get_if<Pointer>(&event);
    return kPointer != nullptr && kPointer->action == PointerAction::kRelease &&
           bounds.contains(kPointer->position);
}

bool press(const Event& event) {
    const auto* const kPointer = std::get_if<Pointer>(&event);
    return kPointer != nullptr && kPointer->action == PointerAction::kPress;
}

Style label_style(Tone tone, const Look& look) {
    const auto& theme = look.theme;
    switch (tone) {
    case Tone::kBanner:
        return {.foreground = theme.paper, .background = theme.accent()};
    case Tone::kQuiet:
        return {.foreground = theme.muted, .background = theme.paper};
    case Tone::kAccent:
        return {.foreground = theme.accent(), .background = theme.paper};
    case Tone::kWarm:
        return {.foreground = theme.warm(), .background = theme.paper};
    default:
        return {.foreground = theme.text, .background = theme.paper};
    }
}

int scale(int value, int old_max, int new_max) {
    const auto kProduct = static_cast<long long>(value) * new_max;
    return old_max == 0 ? 0 : static_cast<int>((kProduct + (old_max / 2)) / old_max);
}

}  // namespace

Label::Label(std::string text, Tone tone) : Widget(false), text_(std::move(text)), tone_(tone) {}

void Label::set_text(std::string text) {
    text_ = std::move(text);
}

std::string_view Label::text() const {
    return text_;
}

void Label::paint(Painter& painter, const Look& look) const {
    const auto kStyle = label_style(tone_, look);
    if (tone_ == Tone::kBanner) {
        painter.fill(kStyle);
        painter.centered(painter.height() / 2, text_, kStyle);
    } else {
        painter.text(0, painter.height() / 2, text_, kStyle);
    }
}

Button::Button(std::string caption, Action action)
    : caption_(std::move(caption)), action_(std::move(action)) {}

void Button::set_caption(std::string caption) {
    caption_ = std::move(caption);
}

bool Button::input(const Event& event) {
    if (activated(event, bounds())) {
        if (action_) {
            action_();
        }
        return true;
    }
    return press(event);
}

void Button::paint(Painter& painter, const Look& look) const {
    auto style = look.ink();
    if (look.focused && !look.pressed) {
        style = {.foreground = look.theme.paper, .background = look.theme.accent()};
    }
    painter.fill(style);
    painter.centered(painter.height() / 2, look.focused ? "› " + caption_ + " ‹" : caption_, style);
}

CheckBox::CheckBox(std::string caption, bool initial)
    : caption_(std::move(caption)), checked_(initial) {}

bool CheckBox::checked() const {
    return checked_;
}

void CheckBox::set_checked(bool checked) {
    checked_ = checked;
}

bool CheckBox::input(const Event& event) {
    if (activated(event, bounds())) {
        checked_ = !checked_;
        return true;
    }
    return press(event);
}

void CheckBox::paint(Painter& painter, const Look& look) const {
    const auto kStyle = look.ink();
    painter.fill(kStyle);
    const auto kPrefix = std::string_view(checked_ ? "[x] " : "[ ] ");
    painter.text(1, painter.height() / 2, std::string(kPrefix) + caption_, kStyle);
}

RadioGroup::RadioGroup(std::vector<std::string> options) : options_(std::move(options)) {
    if (options_.empty()) {
        throw std::invalid_argument("RadioGroup needs at least one choice");
    }
}

std::size_t RadioGroup::selected() const {
    return index_;
}

const std::string& RadioGroup::value() const {
    return options_[index_];
}

bool RadioGroup::input(const Event& event) {
    const auto* const kKey = std::get_if<Key>(&event);
    if (kKey && (*kKey == Key::kLeft || *kKey == Key::kUp)) {
        index_ = (index_ + options_.size() - 1) % options_.size();
        return true;
    }
    if (const auto* const kPointer = std::get_if<Pointer>(&event)) {
        if (kPointer->action == PointerAction::kPress) {
            return true;
        }
        if (activated(event, bounds())) {
            const auto kRow    = static_cast<std::size_t>(kPointer->position.row - bounds().top);
            const auto kHeight = static_cast<std::size_t>(bounds().height);
            const auto kFirst  = index_ < kHeight ? 0 : index_ - kHeight + 1;
            if (kFirst + kRow < options_.size()) {
                index_ = kFirst + kRow;
            }
            return true;
        }
        return false;
    }
    if (activated(event, bounds()) || (kKey && (*kKey == Key::kDown || *kKey == Key::kRight))) {
        index_ = (index_ + 1) % options_.size();
        return true;
    }
    return false;
}

void RadioGroup::paint(Painter& painter, const Look& look) const {
    const auto kHeight = static_cast<std::size_t>(painter.height());
    const auto kFirst  = index_ < kHeight ? 0 : index_ - kHeight + 1;
    for (auto i = kFirst; i < std::min(options_.size(), kFirst + kHeight); ++i) {
        const auto kStyle = i == index_ ? look.ink() : label_style(Tone::kQuiet, look);
        const auto kRow   = static_cast<int>(i - kFirst);
        painter.line(kRow, kStyle);
        painter.text(1, kRow, (i == index_ ? "(●) " : "( ) ") + options_[i], kStyle);
    }
}

Slider::Slider(int maximum, int initial) : maximum_(maximum) {
    if (maximum <= 0) {
        throw std::invalid_argument("Slider expects a positive maximum");
    }
    set_value(initial);
}

int Slider::value() const {
    return value_;
}

void Slider::set_value(int value) {
    value_ = std::clamp(value, 0, maximum_);
}

bool Slider::input(const Event& event) {
    if (const auto* const kPointer = std::get_if<Pointer>(&event)) {
        if (kPointer->action == PointerAction::kPress) {
            original_ = value_;
        } else if (kPointer->action == PointerAction::kRelease) {
            original_.reset();
        }
        if (kPointer->action == PointerAction::kPress || kPointer->action == PointerAction::kMove ||
            kPointer->action == PointerAction::kRelease) {
            const int  kLast   = std::max(0, bounds().width - 1);
            const auto kOffset = static_cast<long long>(kPointer->position.column) - bounds().left;
            const int  kAt     = static_cast<int>(std::clamp<long long>(kOffset, 0, kLast));
            set_value(scale(kAt, kLast, maximum_));
            return true;
        }
        return false;
    }
    const auto* const kKey = std::get_if<Key>(&event);
    if (!kKey) {
        return false;
    }
    switch (*kKey) {
    case Key::kCancel:
        if (!original_) {
            return false;
        }
        value_ = *original_;
        original_.reset();
        break;
    case Key::kLeft:
        set_value(value_ - 1);
        break;
    case Key::kRight:
        if (value_ < maximum_) {
            ++value_;
        }
        break;
    case Key::kHome:
        value_ = 0;
        break;
    case Key::kEnd:
        value_ = maximum_;
        break;
    default:
        return false;
    }
    return true;
}

void Slider::paint(Painter& painter, const Look& look) const {
    const auto kThumb = scale(value_, maximum_, painter.width() - 1);
    const auto kStyle = look.ink();
    const auto kRow   = painter.height() / 2;
    painter.line(kRow, kStyle);
    for (int column = 0; column < painter.width(); ++column) {
        const auto kColor = column <= kThumb ? look.theme.accent() : look.theme.divider;
        painter.text(column, kRow, column == kThumb ? "◆" : "─",
                     {.foreground = kColor, .background = kStyle.background});
    }
}

ProgressBar::ProgressBar(int percent) : Widget(false) {
    set_percent(percent);
}

void ProgressBar::set_percent(int percent) {
    percent_ = std::clamp(percent, 0, kPercentMax);
}

void ProgressBar::paint(Painter& painter, const Look& look) const {
    constexpr int kReadout = 5;
    const auto    kWidth   = std::max(0, painter.width() - kReadout);
    const auto    kFilled  = scale(percent_, kPercentMax, kWidth);
    const auto    kRow     = painter.height() / 2;
    for (int column = 0; column < kWidth; ++column) {
        const auto kColor = column < kFilled ? look.theme.accent() : look.theme.divider;
        painter.text(column, kRow, "━", {.foreground = kColor, .background = look.theme.paper});
    }
    painter.text(kWidth, kRow, std::format(" {:3}%", percent_), look.ink());
}

}  // namespace cpptui
