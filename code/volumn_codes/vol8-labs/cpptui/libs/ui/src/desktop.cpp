#include "cpptui/desktop.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <ranges>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "cpptui/box.hpp"
#include "cpptui/canvas.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/theme.hpp"
#include "cpptui/widget.hpp"
#include "cpptui/window.hpp"

namespace cpptui {

Desktop::Desktop(Size size) : root_(std::make_unique<Box>()) {
    resize(size);
}

Box& Desktop::root() {
    return *root_;
}

const Theme& Desktop::theme() const {
    return theme_;
}

void Desktop::set_theme(Theme theme) {
    theme_ = theme;
}

void Desktop::cycle_theme() {
    for (std::size_t i = 0; i < kThemes.size(); ++i) {
        if (kThemes[i].name == theme_.name) {
            theme_ = kThemes[(i + 1) % kThemes.size()];
            return;
        }
    }
    theme_ = kThemes.front();
}

Window& Desktop::window(std::string title, Size desired, WindowKind kind) {
    windows_.push_back(std::make_unique<Window>(std::move(title), desired, kind));
    return *windows_.back();
}

void Desktop::open(Window& window) {
    if (!std::ranges::contains(windows_, &window, &std::unique_ptr<Window>::get)) {
        throw std::invalid_argument("A window belongs to a different desktop");
    }
    if (active_ == &window || (active_ && active_->modal() && !window.modal())) {
        return;
    }
    if (!std::ranges::contains(stack_, &window)) {
        window.return_to_ = active_;
        window.fit(size_);
    } else if (active_ && active_->modal()) {
        return;
    }
    activate(&window);
}

void Desktop::activate(Window* layer) {
    cancel_pointer();
    hovered_ = nullptr;
    if (layer) {
        std::erase(stack_, layer);
        stack_.push_back(layer);
    }
    active_ = layer;
}

void Desktop::close() {
    if (!active_) {
        return;
    }
    auto* target = active_->return_to_;
    std::erase(stack_, active_);
    if (target && !std::ranges::contains(stack_, target)) {
        target = stack_.empty() ? nullptr : stack_.back();
    }
    activate(target);
}

const Window* Desktop::active() const {
    return active_;
}

void Desktop::resize(Size size) {
    if (size.columns < 0 || size.rows < 0) {
        throw std::invalid_argument("Invalid desktop size");
    }
    cancel_pointer();
    hovered_ = nullptr;
    size_    = size;
    root_->arrange({.width = size.columns, .height = size.rows});
    for (auto* window : stack_) {
        window->fit(size);
    }
}

std::vector<Widget*> Desktop::order(Window* layer) const {
    std::vector<Widget*> result;
    auto&                box = layer ? layer->content_ : *root_;
    box.collect(result);
    return result;
}

Widget* Desktop::current() const {
    const auto kOrder = order(active_);
    if (kOrder.empty()) {
        return nullptr;
    }
    auto* const kSaved = active_ ? active_->focus_ : root_focus_;
    return std::ranges::contains(kOrder, kSaved) ? kSaved : kOrder.front();
}

const Widget* Desktop::focused() const {
    return current();
}

bool Desktop::focus(Widget& widget) {
    if (!std::ranges::contains(order(active_), &widget)) {
        return false;
    }
    (active_ ? active_->focus_ : root_focus_) = &widget;
    return true;
}

void Desktop::traverse(bool backwards) {
    const auto kOrder = order(active_);
    if (kOrder.empty()) {
        return;
    }
    auto&      saved = active_ ? active_->focus_ : root_focus_;
    const auto kHere = std::ranges::find(kOrder, saved);
    const auto kIndex =
        kHere == kOrder.end() ? 0U : static_cast<std::size_t>(kHere - kOrder.begin());
    const auto kStep = backwards ? kOrder.size() - 1 : 1U;
    saved            = kOrder[(kIndex + kStep) % kOrder.size()];
}

Window* Desktop::layer_at(Point point) const {
    for (auto* window : stack_ | std::views::reverse) {
        if (window->modal() || window->bounds().contains(point)) {
            return window;
        }
    }
    return nullptr;
}

Widget* Desktop::hit(Window* layer, Point point) const {
    for (auto* widget : order(layer)) {
        if (widget->bounds().contains(point)) {
            return widget;
        }
    }
    return nullptr;
}

void Desktop::cancel_pointer() {
    if (drag_ && active_) {
        active_->bounds_   = drag_->original;
        active_->desired_  = drag_->preferred;
        active_->centered_ = drag_->centered;
        active_->fit(size_);
    }
    drag_.reset();
    if (auto* widget = std::exchange(captured_, nullptr)) {
        widget->input(Key::kCancel);
    }
}

void Desktop::drag(Point point) {
    if (!active_ || !drag_) {
        return;
    }
    auto      area    = drag_->original;
    const int kAcross = std::clamp(point.column, 0, size_.columns) - drag_->anchor.column;
    const int kDown   = std::clamp(point.row, 0, size_.rows) - drag_->anchor.row;
    if (drag_->resizing) {
        area.width  = std::min(area.width + kAcross, size_.columns - area.left);
        area.height = std::min(area.height + kDown, size_.rows - area.top);
    } else {
        area.left += kAcross;
        area.top += kDown;
    }
    active_->place(area, size_, drag_->resizing);
}

void Desktop::press(Window* layer, Pointer event) {
    activate(layer);
    const auto kPoint = event.position;
    if (layer) {
        if (!layer->bounds().contains(kPoint)) {
            return;  // A modal consumes clicks outside its border.
        }
        if (layer->close_hit(kPoint)) {
            close();
            return;
        }
        const bool kResize = layer->grip_hit(kPoint);
        if (kResize || kPoint.row == layer->bounds().top) {
            drag_ = Drag{
                .anchor    = kPoint,
                .original  = layer->bounds(),
                .preferred = layer->desired_,
                .centered  = layer->centered_,
                .resizing  = kResize,
            };
            return;
        }
    }
    hovered_ = hit(layer, kPoint);
    if (hovered_) {
        focus(*hovered_);
        captured_ = hovered_;
        if (!hovered_->input(event)) {
            captured_ = nullptr;
        }
    }
}

void Desktop::pointer(Pointer event) {
    auto* const kLayer = layer_at(event.position);
    if (event.action == PointerAction::kPress) {
        press(kLayer, event);
        return;
    }
    hovered_ = hit(kLayer, event.position);
    if (event.action == PointerAction::kScrollUp || event.action == PointerAction::kScrollDown) {
        if (hovered_) {
            hovered_->input(event);
        }
        return;
    }
    if (event.action == PointerAction::kHover) {
        return;
    }
    const bool kRelease = event.action == PointerAction::kRelease;
    if (drag_) {
        drag(event.position);
        if (kRelease) {
            drag_.reset();
        }
    } else if (captured_) {
        if (!std::ranges::contains(order(active_), captured_)) {
            cancel_pointer();
            return;
        }
        // Release before the callback: it may immediately open a different window.
        auto* const kReceiver = kRelease ? std::exchange(captured_, nullptr) : captured_;
        kReceiver->input(event);
    }
}

void Desktop::key(Key key) {
    if (key == Key::kQuit) {
        quit();
    } else if (key == Key::kTab || key == Key::kBackTab) {
        cancel_pointer();
        traverse(key == Key::kBackTab);
    } else if (key == Key::kTheme) {
        cycle_theme();
    } else if (key == Key::kCancel && (captured_ || drag_)) {
        cancel_pointer();
    } else {
        auto* const kTarget = current();
        if (kTarget && kTarget->input(key)) {
            return;
        }
        if (key == Key::kCancel) {
            close();
        }
    }
}

void Desktop::quit() {
    running_ = false;
}

bool Desktop::update(const Event& event) {
    if (std::holds_alternative<Tick>(event)) {
        // A tick handler may open or close a window. Visit the original layers at most once.
        const auto kLayers = stack_;
        root_->tick();
        for (auto* window : kLayers) {
            if (std::ranges::contains(stack_, window)) {
                window->content_.tick();
            }
        }
    } else if (const auto* const kResize = std::get_if<Resize>(&event)) {
        resize(kResize->size);
    } else if (const auto* const kPointer = std::get_if<Pointer>(&event)) {
        pointer(*kPointer);
    } else if (const auto* const kKey = std::get_if<Key>(&event)) {
        key(*kKey);
    } else if (const auto* const kInput = std::get_if<TextInput>(&event)) {
        auto* const kTarget = current();
        if (!kTarget || !kTarget->input(event)) {
            if (kInput->text == "q" || kInput->text == "Q") {
                quit();
            } else if (kInput->text == "t" || kInput->text == "T") {
                cycle_theme();
            }
        }
    }
    return running_;
}

Canvas Desktop::frame() const {
    Canvas      canvas(size_, {.foreground = theme_.text, .background = theme_.paper});
    const Scene kScene{
        .theme   = theme_,
        .focus   = current(),
        .hover   = hovered_,
        .pressed = captured_,
    };
    root_->render(canvas, kScene);
    for (const auto* window : stack_) {
        window->render(canvas, kScene, window == active_);
    }
    return canvas;
}

}  // namespace cpptui
