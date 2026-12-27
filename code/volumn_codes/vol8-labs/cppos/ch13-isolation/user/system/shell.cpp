/** @file shell.cpp
 *  @brief Run one foreground child at a time. Keep help and exit in the shell. */
#include "user/runtime/line.hpp"
#include "user/runtime/runtime.hpp"

namespace {
class Shell {
public:
    int run();

private:
    [[nodiscard]] bool execute() const;
    static void        run_child(const Command& command);
    static void        print_status(long status);
    Line               line_;
};

void Shell::print_status(long status) {
    constexpr long kRadix = 10;
    if (status >= kRadix) {
        print_status(status / kRadix);
    }
    const char kDigit = static_cast<char>('0' + (status % kRadix));
    Write(&kDigit, 1);
}

/** @brief Keep the prompt alive even when a child faults. */
void Shell::run_child(const Command& command) {
    const long kPid = Spawn(command.name(), command.args());
    if (kPid < 0) {
        Print("unknown command or spawn failed\n");
        return;
    }
    const long kStatus = Wait(kPid);
    if (kStatus < 0) {
        Print("wait failed\n");
    } else if (kStatus > 0) {
        Print("exit ");
        print_status(kStatus);
        Print("\n");
    }
}

/** @brief Return false only when the user asks the shell to stop. */
bool Shell::execute() const {
    Command command{};
    if (!command.parse(line_.text())) {
        Print("name or arguments too long\n");
    } else if (command.matches("exit")) {
        return false;
    } else if (command.matches("help")) {
        Print(
            "help hello ps mem ls cat NAME write NAME TEXT fault [kernel|text] test check exit\n");
    } else if (!command.empty()) {
        run_child(command);
    }
    return true;
}

int Shell::run() {
    Print("cppos> ");
    for (;;) {
        const long kInput = Read();
        if (kInput < 0) {
            return 1;
        }
        const char kByte = static_cast<char>(kInput);
        switch (line_.push(kByte)) {
        case Edit::kEcho:
            Write(&kByte, 1);
            break;
        case Edit::kErase:
            Print("\b \b");
            break;
        case Edit::kOverflow:
            Print("\nline too long\ncppos> ");
            break;
        case Edit::kReady:
            Print("\n");
            if (!execute()) {
                return 0;
            }
            Print("cppos> ");
            break;
        case Edit::kNone:
            break;
        }
    }
}
}  // namespace

int Main([[maybe_unused]] const char* args) {
    return Shell{}.run();
}
