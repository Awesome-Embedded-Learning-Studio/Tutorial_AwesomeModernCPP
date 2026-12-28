/** @brief Display one file by byte count, without assuming a trailing NUL. */
#include "kernel/fs/fs_config.h"
#include "user/runtime/line.hpp"
#include "user/runtime/runtime.hpp"

int Main(const char* args) {
    Command file{};
    if (!file.parse(args) || file.empty() || file.args_size() != 0) {
        Print("usage: cat NAME\n");
        return 1;
    }
    char       data[fs::kFileSize];
    const long kSize = Load(file.name(), data);
    if (kSize < 0) {
        Print("cat: read failed\n");
        return 1;
    }
    if (kSize > 0 && Write(data, kSize) != kSize) {
        return 1;
    }
    if (kSize == 0 || data[kSize - 1] != '\n') {
        Print("\n");
    }
    return 0;
}
