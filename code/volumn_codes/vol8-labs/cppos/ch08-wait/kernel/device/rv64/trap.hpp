/** @file trap.hpp
 *  @brief A trap switches back to the supervisor call that entered this process. */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "kernel/abi/syscall.hpp"

/** @brief Mirrors a0..a7. The result replaces the first argument on return. */
struct Arguments {
    uintptr_t first;
    uintptr_t second;
    uintptr_t third;
    uintptr_t reserved[4];
    Call      call;
};

struct Context {
    uintptr_t kernel_sp;
    uintptr_t ra;
    uintptr_t sp;
    uintptr_t gp;
    uintptr_t tp;
    uintptr_t temp[3];
    uintptr_t saved[2];
    Arguments args;
    uintptr_t saved_high[10];
    uintptr_t temp_high[4];
    uintptr_t pc;
};
inline constexpr size_t kRegisters             = 32;
inline constexpr size_t kFirstArgumentRegister = 10;
inline constexpr size_t kCallRegister          = 17;
static_assert(offsetof(Context, pc) == kRegisters * sizeof(uintptr_t));
static_assert(offsetof(Context, args) == kFirstArgumentRegister * sizeof(uintptr_t));
static_assert(offsetof(Context, args) + offsetof(Arguments, call) ==
              kCallRegister * sizeof(uintptr_t));

struct Trap {
    uintptr_t cause;
    uintptr_t value;
};

/** @brief Returns with address translation off and no live user TLB entries. */
extern "C" Trap RunUser(Context* context, uintptr_t satp);
