/** @brief RAM directory quotas. Names include the terminating NUL. */
#pragma once

#include <stddef.h>

namespace fs {
inline constexpr size_t kNameSize     = 16;
inline constexpr size_t kMounts       = 16;
/** @brief All names, separators and a caller-supplied terminator. */
inline constexpr size_t kListCapacity = kMounts * kNameSize;
}
