/** @brief Maximum bytes transferred in one console write. */
#pragma once

#include <stddef.h>

namespace console {
inline constexpr size_t kConsoleChunk = 512;
}
