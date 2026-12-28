/** @brief Process table, image loader and startup argument capacities. */
#pragma once

#include <stddef.h>

namespace process {
inline constexpr size_t kNameSize     = 16;
inline constexpr long   kNoParent     = 0;
inline constexpr long   kInitPid      = 1;
inline constexpr size_t kProcessCount = 8;
inline constexpr size_t kMaxSegments  = 8;
inline constexpr size_t kArgumentSize = 128;
}
