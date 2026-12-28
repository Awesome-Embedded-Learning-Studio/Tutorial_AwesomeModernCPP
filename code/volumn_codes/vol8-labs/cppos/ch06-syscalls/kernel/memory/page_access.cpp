#include "kernel/memory/pages.hpp"

/** @brief Only the host test build maintains ASan shadow memory for free pages. */
void SetAccessible([[maybe_unused]] const Page& page, [[maybe_unused]] bool enabled) {}
