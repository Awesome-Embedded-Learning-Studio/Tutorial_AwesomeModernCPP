/** @file line.cpp
 *  @brief Host checks for command parsing and field limits. */
#include "user/runtime/line.hpp"

#include <string>
#include <string_view>

#include "test/check.hpp"
#include "user/runtime/line_config.h"

namespace {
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

}  // namespace

int main() {
    check_fields();
}
