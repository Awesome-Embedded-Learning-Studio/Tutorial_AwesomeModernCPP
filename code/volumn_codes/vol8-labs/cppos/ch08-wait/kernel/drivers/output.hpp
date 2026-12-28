#pragma once

#include "kernel/memory/space.hpp"

/** @brief Copy a bounded message before producing any output. */
long WriteConsole(const Space& space, uintptr_t address, size_t size);
