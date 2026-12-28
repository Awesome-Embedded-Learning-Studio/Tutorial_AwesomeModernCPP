/** @file pages.hpp
 *  @brief Fixed, page-aligned physical arena reserved by the linker in BSS. */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <array>

#include "kernel/memory/page_config.h"

struct alignas(memory::kPageSize) Page {
    std::array<uint64_t, memory::kEntriesPerPage> words;
};
static_assert(sizeof(Page) == memory::kPageSize);

/** @brief Host tests poison returned frames. On hardware no shadow memory is needed. */
void SetAccessible(const Page& page, bool enabled);

class Pages {
public:
    static Pages& self();
    Pages()                                      = default;
    Pages(const Pages&)                          = delete;
    Pages&               operator=(const Pages&) = delete;
    [[nodiscard]] Page*  take();
    [[nodiscard]] Page*  resolve(uintptr_t address);
    [[nodiscard]] bool   release(Page* page);
    [[nodiscard]] size_t available() const { return memory::kPageCount - allocated_; }

private:
    Page   frames_[memory::kPageCount]{};
    bool   used_[memory::kPageCount]{};
    size_t allocated_ = 0;
};
