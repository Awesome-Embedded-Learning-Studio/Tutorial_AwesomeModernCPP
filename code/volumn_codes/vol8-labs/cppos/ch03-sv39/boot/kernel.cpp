/** @brief Walk two independent Sv39 trees before installing one on the CPU. */
#include "kernel/drivers/console.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"
#include "kernel/memory/space.hpp"

extern "C" void KernelMain() {
    {
        constexpr auto kAddress   = memory::kImageBegin;
        constexpr char kMessage[] = "Sv39 ok";
        Space          first;
        Space          second;
        Require(first.create() && second.create(), "root tables");
        Require(first.map(kAddress, Access::kWrite) && second.map(kAddress, Access::kRead), "map");
        Require(first.write(kAddress, kMessage, sizeof(kMessage)), "write");
        char text[sizeof(kMessage)]{};
        Require(second.read(text, kAddress, 1) && text[0] == 0, "shared frame");
        Require(!second.write(kAddress, kMessage, sizeof(kMessage)), "read-only mapping");
        Require(first.string(text, kAddress, sizeof(text)), "read");
        Print(text);
        Print(": private frames, read-only page protected\n");
    }
    Require(Pages::self().available() == memory::kPageCount, "leaked tree");
    Print("page tables released\n");
    Shutdown();
}
