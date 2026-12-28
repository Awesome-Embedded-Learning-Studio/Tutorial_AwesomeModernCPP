/** @file space.hpp
 *  @brief A single owner of one Sv39 tree and its private user frames. */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <memory>

#include "kernel/memory/pages.hpp"

enum class Access : uint8_t {
    kRead,
    kWrite,
    kExecute,
};

/** @note Reset only after leaving this address space and invalidating its TLB entries. */
class Space {
public:
    [[nodiscard]] bool      create();
    void                    reset() { root_.reset(); }
    [[nodiscard]] uintptr_t satp() const;
    /** @brief Map a fresh page. The optional prefix is copied before publication. */
    [[nodiscard]] bool      map(uintptr_t address, Access access, const void* bytes = nullptr,
                                size_t size = 0);
    [[nodiscard]] bool      read(void* dest, uintptr_t source, size_t size) const;
    [[nodiscard]] bool      write(uintptr_t dest, const void* source, size_t size) const;
    [[nodiscard]] bool      string(char* dest, uintptr_t source, size_t capacity) const;

private:
    struct ReleaseTree {
        void operator()(Page* table) const noexcept;
    };
    using Tree = std::unique_ptr<Page, ReleaseTree>;
    [[nodiscard]] uint64_t* walk(uintptr_t address, bool allocate) const;
    [[nodiscard]] bool      check(uintptr_t address, size_t size, bool writing) const;
    Tree                    root_;
};
