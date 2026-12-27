/** @file program.hpp
 *  @brief Read-only directory of embedded user ELF images. */
#pragma once

#include "kernel/process/elf.hpp"

struct Program {
    const char* name;
    Image       image;
};
static_assert(sizeof(Program) == 24);
