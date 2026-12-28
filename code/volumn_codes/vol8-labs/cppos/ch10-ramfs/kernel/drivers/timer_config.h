/** @brief QEMU virt timebase and scheduler frequency. */
#pragma once

#include <stdint.h>

namespace timer {
inline constexpr uint64_t kTicksPerSecond  = 10'000'000;
inline constexpr uint64_t kSlicesPerSecond = 100;
static_assert(kSlicesPerSecond > 0 && kSlicesPerSecond <= kTicksPerSecond);
inline constexpr uint64_t kSliceTicks = kTicksPerSecond / kSlicesPerSecond;
}
