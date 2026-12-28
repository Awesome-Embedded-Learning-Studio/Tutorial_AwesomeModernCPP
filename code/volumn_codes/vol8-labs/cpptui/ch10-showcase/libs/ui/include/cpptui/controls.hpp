#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "cpptui/event.hpp"
#include "cpptui/painter.hpp"
#include "cpptui/widget.hpp"

namespace cpptui {

enum class Tone : std::uint8_t {
    kNormal,
    kQuiet,
    kAccent,
    kWarm,
    kBanner,
};

class Label final : public Widget {
public:
    explicit Label(std::string text, Tone tone = Tone::kNormal);
    void                           set_text(std::string text);
    [[nodiscard]] std::string_view text() const;

private:
    void        paint(Painter& painter, const Look& look) const override;
    std::string text_;
    Tone        tone_;
};

/// A button may own a lambda that captures a unique resource.
class Button final : public Widget {
public:
    using Action = std::move_only_function<void()>;
    Button(std::string caption, Action action);
    void set_caption(std::string caption);
    bool input(const Event& event) override;

private:
    void        paint(Painter& painter, const Look& look) const override;
    std::string caption_;
    Action      action_;
};

class CheckBox final : public Widget {
public:
    explicit CheckBox(std::string caption, bool initial = false);
    [[nodiscard]] bool checked() const;
    void               set_checked(bool checked);
    bool               input(const Event& event) override;

private:
    void        paint(Painter& painter, const Look& look) const override;
    std::string caption_;
    bool        checked_;
};

/// One index represents the active option. Two options cannot be checked at once.
class RadioGroup final : public Widget {
public:
    explicit RadioGroup(std::vector<std::string> options);
    [[nodiscard]] std::size_t        selected() const;
    [[nodiscard]] const std::string& value() const;
    bool                             input(const Event& event) override;

private:
    void                     paint(Painter& painter, const Look& look) const override;
    std::vector<std::string> options_;
    std::size_t              index_{};
};

class Slider final : public Widget {
public:
    explicit Slider(int maximum, int initial = 0);
    [[nodiscard]] int value() const;
    void              set_value(int value);
    bool              input(const Event& event) override;

private:
    void               paint(Painter& painter, const Look& look) const override;
    int                maximum_;
    int                value_{};
    std::optional<int> original_;
};

class ProgressBar final : public Widget {
public:
    explicit ProgressBar(int percent = 0);
    void set_percent(int percent);

private:
    void paint(Painter& painter, const Look& look) const override;
    int  percent_{};
};

}  // namespace cpptui
