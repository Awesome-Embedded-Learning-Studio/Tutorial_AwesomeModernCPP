/** @file line.cpp
 *  @brief Host checks for command editing, field limits and recovery after overflow. */
#include "user/runtime/line.hpp"

#include <cstddef>
#include <string>
#include <string_view>

#include "test/check.hpp"
#include "user/runtime/line_config.h"

namespace {
void check_editing() {
    Line line;
    Check(line.push('\b') == Edit::kNone);
    Check(line.push(shell::kDelete) == Edit::kNone);
    Check(line.push('x') == Edit::kEcho);
    Check(line.push('\b') == Edit::kErase);
    Check(line.push('a') == Edit::kEcho);
    Check(line.push('b') == Edit::kEcho);
    Check(line.push(shell::kDelete) == Edit::kErase);
    Check(line.push('\0') == Edit::kNone);
    Check(line.push('\r') == Edit::kReady);
    Check(std::string_view{line.text()} == "a");
    Check(line.push('\n') == Edit::kNone);
    Check(line.push('\n') == Edit::kReady);
    Check(std::string_view{line.text()}.empty());
}

void check_fields() {
    Command command;
    Check(command.parse("  write  note a  b  "));
    Check(command.matches("write"));
    Check(!command.matches("writ") && !command.matches("writer"));
    Check(std::string_view{command.name()} == "write");
    constexpr std::string_view kTail = "note a  b  ";
    Check(std::string_view{command.args()} == kTail);
    Check(command.args_size() == kTail.size());
    Check(command.parse("   "));
    Check(command.empty() && std::string_view{command.name()}.empty());
    Check(command.args_size() == 0 && std::string_view{command.args()}.empty());
    Check(command.parse("hello"));
    Check(!command.empty() && command.matches("hello"));
    Check(std::string_view{command.name()} == "hello");
    Check(command.args_size() == 0 && std::string_view{command.args()}.empty());
    const std::string kLongName(shell::kNameLimit + 1, 'x');
    Check(!command.parse(kLongName.c_str()));
}

void check_limits() {
    Line              line;
    Command           command;
    const std::string kName(shell::kNameLimit, 'x');
    const std::string kArgs(shell::kArgsLimit, 'y');
    const std::string kLongest = kName + ' ' + kArgs;
    Check(kLongest.size() == shell::kLineLimit);
    for (const char kByte : kLongest) {
        Check(line.push(kByte) == Edit::kEcho);
    }
    Check(line.push('\n') == Edit::kReady);
    Check(command.parse(line.text()));
    Check(command.name()[shell::kNameLimit] == '\0' && command.args()[shell::kArgsLimit] == '\0');
    Check(command.name() == kName && command.args() == kArgs &&
          command.args_size() == shell::kArgsLimit);

    Check(line.push('a') == Edit::kEcho);
    Check(line.push(' ') == Edit::kEcho);
    for (std::size_t i = 0; i <= shell::kArgsLimit; ++i) {
        Check(line.push('b') == Edit::kEcho);
    }
    Check(line.push('\n') == Edit::kReady);
    Check(!command.parse(line.text()));

    for (std::size_t i = 0; i < shell::kLineLimit; ++i) {
        Check(line.push('a') == Edit::kEcho);
    }
    Check(line.push('a') == Edit::kNone);
    Check(line.push('\b') == Edit::kNone);
    Check(line.push('b') == Edit::kNone);
    Check(line.push('\r') == Edit::kOverflow);
    Check(line.push('\n') == Edit::kNone);
    Check(line.push('c') == Edit::kEcho);
    Check(line.push('\n') == Edit::kReady);
    Check(std::string_view{line.text()} == "c");
}
}  // namespace

int main() {
    check_editing();
    check_fields();
    check_limits();
}
