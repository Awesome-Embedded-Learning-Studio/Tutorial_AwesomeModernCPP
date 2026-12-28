/** @brief Returning a frame ends its lifetime. Reuse must not reveal the old bytes. */
#include <memory>

#include "kernel/drivers/console.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"

namespace {
struct ReleasePage {
    void operator()(Page* page) const noexcept {
        Require(Pages::self().release(page), "invalid page release");
    }
};
using OwnedPage = std::unique_ptr<Page, ReleasePage>;
}

extern "C" void KernelMain() {
    auto& pool = Pages::self();
    {
        OwnedPage page(pool.take());
        Require(page != nullptr, "allocation");
        page->words.front() = 1;
    }
    {
        OwnedPage reused(pool.take());
        Require(reused != nullptr && reused->words.front() == 0, "stale bytes");
    }
    Require(pool.available() == memory::kPageCount, "leaked frame");
    Print("reused frame: zeroed\nfree pages: ");
    Decimal(pool.available());
    Print("\n");
    Shutdown();
}
