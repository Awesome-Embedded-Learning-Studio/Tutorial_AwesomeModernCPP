#include <iostream>
#include <string_view>
#include <variant>

#include "cpptui/event.hpp"
#include "decoder.hpp"

namespace {

std::string_view action_name(cpptui::PointerAction action) {
    using cpptui::PointerAction;
    switch (action) {
    case PointerAction::kPress:
        return "按下";
    case PointerAction::kMove:
        return "拖动";
    case PointerAction::kRelease:
        return "松开";
    default:
        return "其他";
    }
}

}  // namespace

int main() {
    cpptui::Decoder decoder;
    decoder.push("\x1b[<0;18;24M");
    decoder.push("\x1b[<32;21;25M");
    decoder.push("\x1b[<0;21;25m");

    std::cout << "列和行从 0 开始\n";
    while (const auto kEvent = decoder.pop()) {
        if (const auto* const kPointer = std::get_if<cpptui::Pointer>(&*kEvent)) {
            const auto kPoint = kPointer->position;
            std::cout << action_name(kPointer->action) << ' ' << kPoint.column << ',' << kPoint.row
                      << '\n';
        }
    }
}
