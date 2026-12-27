/** @brief Sv39 page geometry and the address layout shared with the linker. */
#pragma once

#ifdef __cplusplus
#    include <stddef.h>
#    include <stdint.h>


namespace memory {
#    define CPPOS_LAYOUT(type, name, value) inline constexpr type name = (value)
#else
#    define CPPOS_LAYOUT(type, name, value) PROVIDE(name = (value))
#endif

/** @brief C++ gets typed constants. The linker gets only the symbols it references. */
CPPOS_LAYOUT(size_t, kPageSize, 4096);
CPPOS_LAYOUT(size_t, kStackAlignment, 16);
CPPOS_LAYOUT(uintptr_t, kKernelText, 0x80200000);
CPPOS_LAYOUT(size_t, kKernelRegion, 0x200000);
CPPOS_LAYOUT(uintptr_t, kKernelData, kKernelText + kKernelRegion);
CPPOS_LAYOUT(size_t, kKernelStack, 0x10000);
#undef CPPOS_LAYOUT

#ifdef __cplusplus
inline constexpr size_t kPageCount      = 256;
inline constexpr size_t kEntriesPerPage = kPageSize / sizeof(uint64_t);

static_assert(kKernelText % kKernelRegion == 0);
static_assert(kKernelStack % kStackAlignment == 0);
}
#endif
