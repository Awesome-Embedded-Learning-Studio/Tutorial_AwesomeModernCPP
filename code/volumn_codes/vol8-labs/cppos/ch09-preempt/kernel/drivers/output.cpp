#include "kernel/drivers/output.hpp"

#include <stddef.h>
#include <stdint.h>

#include "kernel/drivers/console.hpp"
#include "kernel/drivers/console_config.h"
#include "kernel/memory/space.hpp"

long WriteConsole(const Space& space, uintptr_t address, size_t size) {
    char text[console::kConsoleChunk];
    if (size > sizeof(text) || !space.read(text, address, size)) {
        return -1;
    }
    for (size_t i = 0; i < size; ++i) {
        Put(text[i]);
    }
    return static_cast<long>(size);
}
