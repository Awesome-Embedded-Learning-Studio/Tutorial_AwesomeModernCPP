/**
 * @file    elf.hpp
 * @brief   A checked load plan for a static RV64 user program.
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "kernel/process/process_config.h"

/** @brief   A borrowed byte range. */
struct Image {
    const unsigned char* data;
    size_t               size;
};

/** @brief   Copy bytes at address and zero the rest of memory_size. */
struct Segment {
    uintptr_t address;
    size_t    memory_size;
    Image     bytes;
    bool      writable;
    bool      executable;
};

/** @brief   Only the first count entries describe mappings. */
struct Executable {
    uintptr_t entry;
    Segment   segments[process::kMaxSegments];
    size_t    count;
};

/**
 * @brief   Validate an ELF64 image without mapping pages.
 * @note    Keep the image alive and unchanged until all segments are copied.
 * @return  False on rejection, leaving output unchanged.
 */
[[nodiscard]] bool ParseElf(Image image, Executable& output);
