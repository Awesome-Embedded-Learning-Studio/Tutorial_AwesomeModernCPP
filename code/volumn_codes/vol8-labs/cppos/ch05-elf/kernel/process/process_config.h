/** @brief Process table, image loader and startup argument capacities. */
#pragma once

#include <stddef.h>

namespace process {
inline constexpr size_t kMaxSegments  = 8;
inline constexpr size_t kArgumentSize = 128;
}
