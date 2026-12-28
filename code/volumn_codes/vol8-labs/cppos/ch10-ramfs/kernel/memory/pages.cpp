#include "kernel/memory/pages.hpp"

#include <stddef.h>
#include <stdint.h>

#include "kernel/memory/page_config.h"

Pages& Pages::self() {
    static constinit Pages g_pages;
    return g_pages;
}

Page* Pages::take() {
    for (size_t i = 0; i < memory::kPageCount; ++i) {
        if (!used_[i]) {
            auto& page = frames_[i];
            used_[i]   = true;
            ++allocated_;
            SetAccessible(page, true);
            page.words.fill(0);
            return &page;
        }
    }
    return nullptr;
}

Page* Pages::resolve(uintptr_t address) {
    const auto kOffset = address - reinterpret_cast<uintptr_t>(frames_);
    if (kOffset >= sizeof(frames_) || kOffset % memory::kPageSize != 0) {
        return nullptr;
    }
    const size_t kIndex = kOffset / memory::kPageSize;
    return used_[kIndex] ? &frames_[kIndex] : nullptr;
}

bool Pages::release(Page* page) {
    const auto* owned = resolve(reinterpret_cast<uintptr_t>(page));
    if (!owned) {
        return false;
    }
    SetAccessible(*owned, false);
    used_[owned - frames_] = false;
    --allocated_;
    return true;
}
