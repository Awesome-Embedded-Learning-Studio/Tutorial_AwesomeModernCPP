#include "kernel/memory/space.hpp"

#include <stddef.h>
#include <stdint.h>

#include <algorithm>
#include <bit>
#include <memory>
#include <span>
#include <utility>

#include "base/bytes.hpp"
#include "kernel/drivers/console.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"

namespace {
constexpr uint64_t  kValid       = 1U << 0U;
constexpr uint64_t  kRead        = 1U << 1U;
constexpr uint64_t  kWrite       = 1U << 2U;
constexpr uint64_t  kExecute     = 1U << 3U;
constexpr uint64_t  kUser        = 1U << 4U;
constexpr uint64_t  kAccessed    = 1U << 6U;
constexpr uint64_t  kDirty       = 1U << 7U;
constexpr uint64_t  kLeaf        = kValid | kRead | kAccessed | kDirty;
constexpr unsigned  kPpnShift    = 10;
constexpr unsigned  kIndexBits   = std::countr_zero(memory::kEntriesPerPage);
constexpr unsigned  kMiddleShift = memory::kPageShift + kIndexBits;
constexpr unsigned  kRootShift   = kMiddleShift + kIndexBits;
constexpr uintptr_t kSatpSv39    = 8ULL << 60U;
static_assert(std::has_single_bit(memory::kEntriesPerPage));

constexpr size_t index_of(uintptr_t address, unsigned shift) {
    return (address >> shift) & (memory::kEntriesPerPage - 1U);
}

constexpr uint64_t encode(uintptr_t address) {
    return (address >> memory::kPageShift) << kPpnShift;
}

uint64_t encode(const Page* page) {
    return encode(reinterpret_cast<uintptr_t>(page));
}

Page* frame(uint64_t entry) {
    auto* page = Pages::self().resolve((entry >> kPpnShift) << memory::kPageShift);
    Require(page != nullptr, "invalid physical frame");
    return page;
}

struct ReleasePage {
    void operator()(Page* page) const noexcept {
        Require(Pages::self().release(page), "invalid page release");
    }
};
using OwnedPage = std::unique_ptr<Page, ReleasePage>;

uint64_t permissions(Access access) {
    switch (access) {
    case Access::kWrite:
        return kLeaf | kUser | kWrite;
    case Access::kExecute:
        return kLeaf | kUser | kExecute;
    case Access::kRead:
        return kLeaf | kUser;
    }
    return 0;
}
}

/** @brief User leaves own their frames. Supervisor leaves only alias the kernel. */
void Space::ReleaseTree::operator()(Page* table) const noexcept {
    for (const auto kEntry : table->words) {
        if ((kEntry & kValid) == 0) {
            continue;
        }
        if ((kEntry & kRead) == 0) {
            (*this)(frame(kEntry));
        } else if ((kEntry & kUser) != 0) {
            ReleasePage{}(frame(kEntry));
        }
    }
    ReleasePage{}(table);
}

bool Space::create() {
    if (root_) {
        return false;
    }
    Tree root(Pages::self().take());
    Tree supervisor(Pages::self().take());
    if (!root || !supervisor) {
        return false;
    }
    constexpr auto kRoot = index_of(memory::kKernelText, kRootShift);
    constexpr auto kText = index_of(memory::kKernelText, kMiddleShift);
    constexpr auto kData = index_of(memory::kKernelData, kMiddleShift);
    static_assert(kRoot == index_of(memory::kKernelData, kRootShift) && kText != kData);
    supervisor->words[kText] = encode(memory::kKernelText) | kLeaf | kExecute;
    supervisor->words[kData] = encode(memory::kKernelData) | kLeaf | kWrite;
    root->words[kRoot]       = encode(supervisor.release()) | kValid;
    root_                    = std::move(root);
    return true;
}

uintptr_t Space::satp() const {
    if (!root_) {
        return 0;
    }
    return kSatpSv39 | (reinterpret_cast<uintptr_t>(root_.get()) >> memory::kPageShift);
}

/** @brief Construct a missing branch privately. Publish it only after the last allocation. */
uint64_t* Space::walk(uintptr_t address, bool allocate) const {
    if (!root_ || address < memory::kPageSize || address >= memory::kUserTop) {
        return nullptr;
    }
    Page*     table = root_.get();
    Tree      branch;
    uint64_t* link = nullptr;
    for (unsigned shift = kRootShift; shift > memory::kPageShift; shift -= kIndexBits) {
        auto& entry = table->words[index_of(address, shift)];
        if (entry == 0 && allocate) {
            auto* next = Pages::self().take();
            if (!next) {
                return nullptr;
            }
            if (!branch) {
                branch.reset(next);
                link = &entry;
            } else {
                entry = encode(next) | kValid;
            }
            table = next;
        } else if ((entry & (kValid | kRead)) == kValid) {
            table = frame(entry);
        } else {
            return nullptr;
        }
    }
    if (link) {
        *link = encode(branch.release()) | kValid;
    }
    return &table->words[index_of(address, memory::kPageShift)];
}

bool Space::map(uintptr_t address, Access access, const void* bytes, size_t size) {
    const auto kFlags = permissions(access);
    if (address % memory::kPageSize != 0 || size > memory::kPageSize || (size != 0 && !bytes) ||
        kFlags == 0) {
        return false;
    }
    OwnedPage page(Pages::self().take());
    if (!page) {
        return false;
    }
    auto* entry = walk(address, true);
    if (!entry || *entry != 0) {
        return false;
    }
    CopyBytes(page.get(), bytes, size);
    *entry = encode(page.release()) | kFlags;
    return true;
}

/** @brief Validate the entire range before copying even its first byte. */
bool Space::check(uintptr_t address, size_t size, bool writing) const {
    if (address >= memory::kUserTop || size > memory::kUserTop - address) {
        return false;
    }
    const auto kNeed = kValid | kRead | kUser | (writing ? kWrite : 0U);
    for (uintptr_t cursor = address; cursor < address + size;
         cursor += memory::kPageSize - (cursor % memory::kPageSize)) {
        const auto* entry = walk(cursor, false);
        if (!entry || (*entry & kNeed) != kNeed) {
            return false;
        }
    }
    return true;
}

bool Space::read(void* dest, uintptr_t source, size_t size) const {
    if ((!dest && size != 0) || !check(source, size, false)) {
        return false;
    }
    std::span output(static_cast<unsigned char*>(dest), size);
    while (!output.empty()) {
        const auto* page = frame(*walk(source, false));
        const auto  kBytes =
            std::as_bytes(std::span(page->words)).subspan(source % memory::kPageSize);
        const size_t kCount = std::min(output.size(), kBytes.size());
        CopyBytes(output.data(), kBytes.data(), kCount);
        output = output.subspan(kCount);
        source += kCount;
    }
    return true;
}

bool Space::write(uintptr_t dest, const void* source, size_t size) const {
    if ((!source && size != 0) || !check(dest, size, true)) {
        return false;
    }
    std::span input(static_cast<const unsigned char*>(source), size);
    while (!input.empty()) {
        auto*      page = frame(*walk(dest, false));
        const auto kBytes =
            std::as_writable_bytes(std::span(page->words)).subspan(dest % memory::kPageSize);
        const size_t kCount = std::min(input.size(), kBytes.size());
        CopyBytes(kBytes.data(), input.data(), kCount);
        input = input.subspan(kCount);
        dest += kCount;
    }
    return true;
}

bool Space::string(char* dest, uintptr_t source, size_t capacity) const {
    for (size_t i = 0; i < capacity; ++i) {
        if (!read(dest + i, source + i, 1)) {
            return false;
        }
        if (dest[i] == '\0') {
            return true;
        }
    }
    return false;
}
