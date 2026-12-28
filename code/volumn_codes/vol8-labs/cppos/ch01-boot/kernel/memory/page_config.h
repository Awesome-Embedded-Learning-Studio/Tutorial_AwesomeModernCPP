#pragma once

#ifdef __cplusplus
#    include <stddef.h>
#    include <stdint.h>

namespace memory {
#    define CPPOS_LAYOUT(type, name, value) inline constexpr type name = (value)
#else
#    define CPPOS_LAYOUT(type, name, value) PROVIDE(name = (value))
#endif

// C++ 使用带类型的常量，链接脚本使用同名符号。
CPPOS_LAYOUT(size_t, kPageSize, 4096);
CPPOS_LAYOUT(size_t, kStackAlignment, 16);
CPPOS_LAYOUT(uintptr_t, kKernelText, 0x80200000);
CPPOS_LAYOUT(size_t, kKernelRegion, 0x200000);
CPPOS_LAYOUT(uintptr_t, kKernelData, kKernelText + kKernelRegion);
CPPOS_LAYOUT(size_t, kKernelStack, 0x10000);
#undef CPPOS_LAYOUT

#ifdef __cplusplus

static_assert(kKernelText % kKernelRegion == 0);
static_assert(kKernelStack % kStackAlignment == 0);
}
#endif
