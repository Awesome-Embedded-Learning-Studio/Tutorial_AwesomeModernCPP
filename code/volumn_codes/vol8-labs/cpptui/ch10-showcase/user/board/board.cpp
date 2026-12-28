#include "board.hpp"

#include <array>
#include <chrono>
#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "cpptui/box.hpp"
#include "cpptui/canvas.hpp"
#include "cpptui/controls.hpp"
#include "cpptui/event.hpp"
#include "cpptui/geometry.hpp"
#include "cpptui/graphics.hpp"
#include "cpptui/table.hpp"
#include "cpptui/text_field.hpp"
#include "cpptui/theme.hpp"
#include "cpptui/window.hpp"

namespace cpptui::demo {
namespace {

constexpr Size kMinimum{.columns = 68, .rows = 24};
constexpr Size kDialog{.columns = 54, .rows = 16};
constexpr Size kViewer{.columns = 46, .rows = 11};
constexpr int  kStepHz       = 10;
constexpr int  kRateSteps    = 19;
constexpr int  kDefaultStep  = 4;
constexpr int  kProgressStep = 5;
constexpr int  kDone         = 100;
constexpr auto kLine         = Length::fixed(1);
constexpr auto kActions      = Length::fixed(3);
constexpr auto kFrameTime    = std::chrono::milliseconds(80);

// Pairs of pixel rows share a terminal cell. The map needs no special symbol font.
constexpr std::array<std::string_view, 10> kBoard{
    "  ++++++++++++++  ", " +oooooooooooooo+ ", " +..++......++..+ ", "sss.+.######.++.+ ",
    "sss.+.#x###@.+.g+ ", "sss.+.#####@.+.r+ ", "sss.+.######.++.+ ", " +..++......++..+ ",
    " +oooooooooooooo+ ", "  ++++++++++++++  ",
};
constexpr std::array kSwatches{
    Swatch{.symbol = '+', .color = 0x48ADA5}, Swatch{.symbol = '.', .color = 0x1F7877},
    Swatch{.symbol = 'o', .color = 0xF7D496}, Swatch{.symbol = 's', .color = 0xB6CBD5},
    Swatch{.symbol = '#', .color = 0x172139}, Swatch{.symbol = 'x', .color = 0xF3F4EE},
    Swatch{.symbol = '@', .color = 0x6B7DA6}, Swatch{.symbol = 'g', .color = 0xB8F580},
    Swatch{.symbol = 'r', .color = 0xFF7D72},
};

std::string_view flag(const CheckBox& box) {
    return box.checked() ? "已启用" : "关闭";
}

}  // namespace

BoardStudio::BoardStudio(Size size)
    : size_(size),
      desktop_(size),
      confirm_(desktop_.window("确认这份配置", kDialog, WindowKind::kModal)),
      history_(desktop_.window("上次应用的配置  /  拖动标题栏", kViewer)) {
    auto& page = desktop_.root();
    page.padding(2, 1);
    page.add<Label>(kLine, "BOARD STUDIO   /   开发板配置实验室", Tone::kBanner);
    page.add<Label>(kLine, "");
    auto& body = page.add<Box>(Length::flex(), Axis::kRow, 2);
    project(body.add<Box>(Length::flex(3)));
    peripherals(body.add<Box>(Length::flex(5)));
    actions();
    dialogs();
    refresh();
    desktop_.focus(*generate_);
}

void BoardStudio::project(Box& panel) {
    panel.title("工程");
    panel.padding(2, 1);
    panel.add<Label>(kLine, "项目名称", Tone::kQuiet);
    name_ = &panel.add<TextField>(kLine, "温度记录仪");
    panel.add<Label>(kLine, "");
    panel.add<Label>(kLine, "目标芯片   ↑↓", Tone::kQuiet);
    const std::vector<std::string> kModels{
        "STM32F407VET6", "STM32F103C8T6", "STM32F407ZGT6", "STM32F103ZET6",
        "STM32F411CEU6", "STM32F401CCU6", "STM32F429ZIT6", "STM32F446RET6",
    };
    target_ = &panel.add<ListView>(Length::flex(), kModels);
    panel.add<Label>(kLine, "");
    panel.add<Label>(kLine, "构建模式", Tone::kQuiet);
    const std::vector<std::string> kProfiles{"Debug", "Release"};
    profile_ = &panel.add<RadioGroup>(Length::fixed(static_cast<int>(kProfiles.size())), kProfiles);
}

void BoardStudio::peripherals(Box& panel) {
    panel.title("采集设置");
    panel.padding(2, 1);
    constexpr int kRowsPerCell = 2;
    auto& board = panel.add<Box>(Length::fixed(static_cast<int>(kBoard.size()) / kRowsPerCell),
                                 Axis::kRow, 1);
    board.add<Sprite>(Length::fixed(static_cast<int>(kBoard.front().size())), kBoard, kSwatches);
    auto& info    = board.add<Box>(Length::flex());
    target_label_ = &info.add<Label>(Length::flex(), "", Tone::kAccent);
    info.add<Label>(kLine, "模拟设备", Tone::kQuiet);
    active_label_ = &info.add<Label>(Length::flex(), "", Tone::kWarm);
    panel.add<Label>(Length::flex(), "");
    serial_ = &panel.add<CheckBox>(kLine, "USART   串口日志", true);
    spi_    = &panel.add<CheckBox>(kLine, "SPI     外部存储", false);
    i2c_    = &panel.add<CheckBox>(kLine, "I2C     温度传感器", true);
    panel.add<Label>(Length::flex(), "");
    rate_label_ = &panel.add<Label>(kLine, "", Tone::kQuiet);
    rate_       = &panel.add<Slider>(kLine, kRateSteps, kDefaultStep);
}

void BoardStudio::actions() {
    auto& page   = desktop_.root();
    auto& status = page.add<Box>(kLine, Axis::kRow, 1);
    notice_      = &status.add<Spinner>(Length::flex(2), "仅在内存中模拟，不写入设备");
    notice_->set_running(false);
    progress_     = &status.add<ProgressBar>(Length::flex());
    auto& buttons = page.add<Box>(kActions, Axis::kRow, 2);
    generate_     = &buttons.add<Button>(Length::flex(), "预览配置", [this] { preview(); });
    inspect_ =
        &buttons.add<Button>(Length::flex(), "查看记录", [this] { desktop_.open(history_); });
    inspect_->enable(false);
    buttons.add<Button>(Length::flex(), "切换配色", [this] { desktop_.cycle_theme(); });
    buttons.add<Button>(Length::flex(), "退出", [this] { desktop_.quit(); });
    page.add<Label>(kLine, "Tab 切换   Enter 确认   Esc 取消   F2 配色   Ctrl+C 退出",
                    Tone::kQuiet);
}

void BoardStudio::dialogs() {
    const std::vector<Column> kColumns{{.title = "选项", .width = 16}, {.title = "取值"}};
    auto&                     body = confirm_.content();
    body.padding(2, 1);
    draft_        = &body.add<Table>(Length::flex(), kColumns, std::vector<Row>{});
    auto& buttons = body.add<Box>(kActions, Axis::kRow, 2);
    cancel_       = &buttons.add<Button>(Length::flex(), "取消", [this] { desktop_.close(); });
    buttons.add<Button>(Length::flex(), "应用到模拟器", [this] { apply(); });
    saved_ = &history_.content().add<Table>(Length::flex(), kColumns, std::vector<Row>{});
    history_.content().add<Label>(kLine, " 拖动右下角调整大小   Esc 关闭", Tone::kQuiet);
}

void BoardStudio::refresh() {
    target_label_->set_text(std::string(target_->value()));
    const int kEnabled = static_cast<int>(serial_->checked()) + static_cast<int>(spi_->checked()) +
                         static_cast<int>(i2c_->checked());
    active_label_->set_text(std::format("启用 {} 路", kEnabled));
    rate_label_->set_text(std::format("采样频率   {} Hz   ←→", (rate_->value() + 1) * kStepHz));
}

std::vector<Row> BoardStudio::settings() const {
    return {
        {"工程", std::string(name_->text())},
        {"芯片", std::string(target_->value())},
        {"构建模式", profile_->value()},
        {"USART", std::string(flag(*serial_))},
        {"SPI", std::string(flag(*spi_))},
        {"I2C", std::string(flag(*i2c_))},
        {"采样频率", std::format("{} Hz", (rate_->value() + 1) * kStepHz)},
    };
}

void BoardStudio::preview() {
    if (applying_) {
        applying_ = false;
        notice_->set_running(false);
        notice_->set_message("已停止，之前的记录不变");
        generate_->set_caption("预览配置");
        progress_->set_percent(0);
        return;
    }
    if (name_->text().empty()) {
        notice_->set_message("请填写项目名称");
        desktop_.focus(*name_);
        return;
    }
    pending_ = settings();
    draft_->replace(pending_);
    desktop_.open(confirm_);
    desktop_.focus(*cancel_);
}

void BoardStudio::apply() {
    desktop_.close();
    applying_ = true;
    percent_  = 0;
    progress_->set_percent(percent_);
    notice_->set_running(true);
    notice_->set_message("正在应用预览中的配置");
    generate_->set_caption("停止模拟");
}

void BoardStudio::advance() {
    percent_ += kProgressStep;
    progress_->set_percent(percent_);
    if (percent_ < kDone) {
        return;
    }
    applying_ = false;
    saved_->replace(std::move(pending_));
    notice_->set_running(false);
    notice_->set_message("已应用，打开记录可查看快照");
    generate_->set_caption("预览配置");
    inspect_->enable(true);
    // Do not steal focus if someone started editing the next project meanwhile.
    if (desktop_.focused() == generate_) {
        desktop_.focus(*inspect_);
    }
}

std::chrono::milliseconds BoardStudio::interval() const {
    return applying_ ? kFrameTime : std::chrono::milliseconds::zero();
}

bool BoardStudio::fits() const {
    return size_.columns >= kMinimum.columns && size_.rows >= kMinimum.rows;
}

bool BoardStudio::update(const Event& event) {
    if (const auto* const kResize = std::get_if<Resize>(&event)) {
        size_ = kResize->size;
    } else if (std::holds_alternative<Tick>(event) && applying_) {
        advance();
    } else if (!fits()) {
        const auto* const kText = std::get_if<TextInput>(&event);
        const auto* const kKey  = std::get_if<Key>(&event);
        if (kText) {
            return kText->text != "q" && kText->text != "Q";
        }
        return kKey == nullptr || *kKey != Key::kQuit;
    }
    const bool kKeepRunning = desktop_.update(event);
    refresh();
    return kKeepRunning;
}

Canvas BoardStudio::frame() const {
    if (fits()) {
        return desktop_.frame();
    }
    const auto& theme = desktop_.theme();
    const Style kHint{.foreground = theme.accent(), .background = theme.paper};
    Canvas      canvas(size_, kHint);
    canvas.write({}, std::format("Q 退出  请放大至 {}×{}", kMinimum.columns, kMinimum.rows), kHint);
    return canvas;
}

}  // namespace cpptui::demo
