#pragma once

#include <chrono>
#include <vector>

#include "cpptui/box.hpp"
#include "cpptui/canvas.hpp"
#include "cpptui/controls.hpp"
#include "cpptui/desktop.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/graphics.hpp"
#include "cpptui/table.hpp"
#include "cpptui/text_field.hpp"
#include "cpptui/window.hpp"

namespace cpptui::demo {

/// A simulated configuration session. The two sets of rows never touch hardware or files.
class BoardStudio {
public:
    explicit BoardStudio(Size size);
    [[nodiscard]] Canvas                    frame() const;
    [[nodiscard]] std::chrono::milliseconds interval() const;
    bool                                    update(const Event& event);

private:
    void                           project(Box& panel);
    void                           peripherals(Box& panel);
    void                           actions();
    void                           dialogs();
    void                           preview();
    void                           apply();
    void                           advance();
    void                           refresh();
    [[nodiscard]] bool             fits() const;
    [[nodiscard]] std::vector<Row> settings() const;

    Size    size_;
    Desktop desktop_;
    Window& confirm_;
    Window& history_;

    // These nodes belong to desktop_. They stay alive when their window is closed.
    TextField*       name_{};
    ListView*        target_{};
    RadioGroup*      profile_{};
    CheckBox*        serial_{};
    CheckBox*        spi_{};
    CheckBox*        i2c_{};
    Slider*          rate_{};
    Label*           rate_label_{};
    Label*           target_label_{};
    Label*           active_label_{};
    Spinner*         notice_{};
    ProgressBar*     progress_{};
    Button*          generate_{};
    Button*          inspect_{};
    Button*          cancel_{};
    Table*           draft_{};
    Table*           saved_{};
    int              percent_{};
    bool             applying_{};
    std::vector<Row> pending_;
};

}  // namespace cpptui::demo
