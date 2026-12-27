#pragma once

#include <stddef.h>

#include <algorithm>

/** @brief Copy disjoint byte ranges. Neither address needs word alignment. */
inline void CopyBytes(void* target, const void* source, size_t size) noexcept {
    if (size != 0) {
        std::copy_n(static_cast<const unsigned char*>(source), size,
                    static_cast<unsigned char*>(target));
    }
}
