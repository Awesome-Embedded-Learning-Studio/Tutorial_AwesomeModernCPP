/** @file load.hpp
 *  @brief Build a new address space off-CPU. No ELF bytes are retained. */
#pragma once

#include "kernel/device/rv64/trap.hpp"
#include "kernel/memory/space.hpp"
#include "kernel/process/elf.hpp"

/** @brief On failure a previously empty space remains empty. */
[[nodiscard]] bool LoadUser(Space& space, Context& context, Image image, const char* args);
