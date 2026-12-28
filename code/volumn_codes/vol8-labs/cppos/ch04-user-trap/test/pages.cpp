#include "kernel/memory/pages.hpp"

#include <stdint.h>

#include <sanitizer/asan_interface.h>

#include "kernel/memory/page_config.h"
#include "test/check.hpp"

int main() {
    Page* all[memory::kPageCount];
    for (auto& page : all) {
        page = Pages::self().take();
        Check(page != nullptr && reinterpret_cast<uintptr_t>(page) % memory::kPageSize == 0);
        page->words.back() = 99;
    }
    Check(Pages::self().take() == nullptr && Pages::self().available() == 0);
    Page foreign{};
    Check(!Pages::self().release(&foreign));
    Check(!Pages::self().release(nullptr));
    for (auto* page : all) {
        Check(Pages::self().release(page));
        Check(__asan_address_is_poisoned(page) != 0);
        Check(!Pages::self().release(page));
    }
    auto* page = Pages::self().take();
    Check(__asan_address_is_poisoned(page) == 0);
    Check(page != nullptr && page->words.back() == 0);
    Check(Pages::self().release(page));
    Check(Pages::self().available() == memory::kPageCount);
}
