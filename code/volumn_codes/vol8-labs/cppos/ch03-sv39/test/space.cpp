#include "kernel/memory/space.hpp"

#include <stdint.h>
#include <string.h>

#include <array>
#include <utility>

#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"
#include "test/check.hpp"

namespace {
constexpr uintptr_t kBoundary = memory::kPageSize * memory::kEntriesPerPage;
constexpr uintptr_t kPrevious = kBoundary - memory::kPageSize;
constexpr uintptr_t kCode     = kBoundary + memory::kPageSize;
constexpr uintptr_t kCrossing = kBoundary - 2;

void test_ranges() {
    Space first;
    Space second;
    Check(first.create() && second.create() && !first.create());
    Check(first.satp() != second.satp());
    Check(!first.map(0, Access::kWrite));
    Check(!first.map(memory::kUserTop, Access::kWrite));
    Check(!first.map(memory::kKernelText, Access::kWrite));
    Check(first.map(kPrevious, Access::kWrite));
    Check(first.map(kBoundary, Access::kWrite));
    Check(!first.map(kBoundary, Access::kWrite));
    Check(first.map(kCode, Access::kExecute, "rx", sizeof("rx")));
    Check(second.map(kBoundary, Access::kWrite));
    constexpr char kText[] = "abcde";
    char           buffer[sizeof(kText)]{};
    Check(first.write(kCrossing, kText, sizeof(kText)));
    Check(first.string(buffer, kCrossing, sizeof(buffer)) && strcmp(buffer, kText) == 0);
    Check(!first.string(buffer, kCrossing, sizeof(buffer) - 1));
    Check(second.read(buffer, kBoundary, 1) && buffer[0] == 0);
    Check(!first.write(kCode - 1, "x", 2));
    Check(first.read(buffer, kCode - 1, 1) && buffer[0] == 0);
    Check(!first.read(buffer, kCode + memory::kPageSize - 1, 2));
    Check(!first.read(buffer, UINTPTR_MAX, 2));
    Check(!first.read(buffer, kBoundary, SIZE_MAX));
    Check(!first.write(memory::kKernelData, "", 1));
    Check(!first.write(kBoundary, nullptr, 1));
    Check(!first.read(nullptr, kBoundary, 1));
    first.reset();
    Check(!first.read(buffer, kBoundary, 1));
}

void map_failure() {
    Space space;
    Check(space.create());
    constexpr size_t                      kInsufficient = 2;
    auto&                                 pool          = Pages::self();
    std::array<Page*, memory::kPageCount> held{};
    size_t                                count = 0;
    while (pool.available() > kInsufficient) {
        auto* page = pool.take();
        Check(page != nullptr);
        held[count++] = page;
    }
    Check(!space.map(memory::kImageBegin, Access::kWrite));
    Check(pool.available() == kInsufficient);
    while (count > 0) {
        Check(pool.release(held[--count]));
    }
    Check(space.map(memory::kImageBegin, Access::kWrite));
}

void transfer_ownership() {
    Space first;
    Check(first.create() && first.map(kBoundary, Access::kWrite));
    const auto kRoot      = first.satp();
    const auto kAvailable = Pages::self().available();
    Space      second     = std::move(first);
    Check(second.satp() == kRoot);
    Space third;
    Check(third.create());
    third = std::move(second);
    Check(third.satp() == kRoot);
    Check(Pages::self().available() == kAvailable);
}
}

int main() {
    map_failure();
    test_ranges();
    transfer_ownership();
    Check(Pages::self().available() == memory::kPageCount);
    constexpr size_t kRounds = 3;
    for (size_t i = 0; i < kRounds; ++i) {
        Space space;
        Check(space.create());
        uintptr_t address = memory::kPageSize;
        while (space.map(address, Access::kWrite)) {
            address += memory::kPageSize;
        }
        Check(Pages::self().available() == 0);
    }
    Check(Pages::self().available() == memory::kPageCount);
}
