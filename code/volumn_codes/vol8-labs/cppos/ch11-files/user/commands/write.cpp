/** @brief Store the argument tail as file data without its terminator. */
#include "user/runtime/line.hpp"
#include "user/runtime/runtime.hpp"

int Main(const char* args) {
    Command file{};
    if (!file.parse(args) || file.empty() || file.args_size() == 0) {
        Print("usage: write NAME TEXT\n");
        return 1;
    }
    if (Save(file.name(), file.args(), file.args_size()) != static_cast<long>(file.args_size())) {
        Print("write: save failed\n");
        return 1;
    }
    return 0;
}
