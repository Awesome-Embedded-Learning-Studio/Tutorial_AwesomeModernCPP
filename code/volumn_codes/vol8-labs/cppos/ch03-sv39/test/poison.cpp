#include <sanitizer/asan_interface.h>

#include "kernel/drivers/console.hpp"
#include "kernel/memory/pages.hpp"
#include "test/check.hpp"

void Require(bool condition, [[maybe_unused]] const char* message) {
    Check(condition);
}

void SetAccessible(const Page& page, bool enabled) {
    if (enabled) {
        __asan_unpoison_memory_region(&page, sizeof(page));
    } else {
        __asan_poison_memory_region(&page, sizeof(page));
    }
}
