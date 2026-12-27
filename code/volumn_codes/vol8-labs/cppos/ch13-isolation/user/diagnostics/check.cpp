/** @file check.cpp
 *  @brief Check isolation, process reaping and system call buffer validation. */
#include <stddef.h>
#include <stdint.h>

#include "kernel/memory/page_config.h"
#include "kernel/process/process_config.h"
#include "user/runtime/runtime.hpp"

namespace {
/** @brief The same virtual address must have private, initially zero storage in each process. */
volatile unsigned  g_probe;
constexpr unsigned kParentValue = 73;
constexpr int      kChildStatus = 37;

/** @brief Hold every child slot until the next spawn is refused, then reap each child once. */
class ChildBatch {
public:
    [[nodiscard]] bool run();

private:
    /** @brief Count init, shell and this program. A nested shell may take another slot. */
    static constexpr size_t kLiveProcesses = 3;
    static constexpr size_t kMaxChildren   = process::kProcessCount - kLiveProcesses;
    static_assert(kMaxChildren > 0 && kMaxChildren <= '9' - '0');
    long   children_[kMaxChildren]{};
    size_t count_ = 0;
};

bool ChildBatch::run() {
    while (count_ < kMaxChildren) {
        const long kPid = Spawn("check", "child");
        if (kPid < 0) {
            break;
        }
        children_[count_++] = kPid;
    }
    if (count_ == 0) {
        return false;
    }
    const long kExtra = Spawn("check", "child");
    bool       passed = kExtra == -1;
    if (kExtra >= 0) {
        Wait(kExtra);
    }
    for (size_t i = 0; i < count_; ++i) {
        const long kStatus = Wait(children_[i]);
        const long kRepeat = Wait(children_[i]);
        if (kStatus != kChildStatus || kRepeat != -1) {
            passed = false;
        }
    }
    if (!passed || g_probe != kParentValue) {
        return false;
    }
    const char kCount[] = {static_cast<char>('0' + count_), '\n', '\0'};
    Print("child slots: ");
    Print(kCount);
    return true;
}

/** @brief Reuse the released slots and verify the child's exit status each time. */
bool check_reuse() {
    constexpr unsigned kReuseRounds = 32;
    for (unsigned i = 0; i < kReuseRounds; ++i) {
        const long kPid = Spawn("check", "child");
        if (kPid < 0 || Wait(kPid) != kChildStatus || g_probe != kParentValue) {
            return false;
        }
    }
    return true;
}

/** @brief Transfer the same two bytes into a stack buffer, across its limit and into code. */
bool check_buffers() {
    constexpr char      kFile[]   = "sample";
    constexpr size_t    kSize     = sizeof("ab") - 1;
    constexpr uintptr_t kLastByte = memory::kUserTop - 1;
    char                data[kSize];
    if (Load(kFile, data) != static_cast<long>(kSize) || data[0] != 'a' || data[1] != 'b') {
        return false;
    }
    return WriteAddress(kLastByte, kSize) == -1 && LoadAddress(kFile, kLastByte, kSize) == -1 &&
           LoadAddress(kFile, memory::kImageBegin, kSize) == -1;
}
}  // namespace

int Main(const char* args) {
    if (g_probe != 0) {
        Print("check: nonzero bss\n");
        return 1;
    }
    if (args[0] != '\0') {
        g_probe = kChildStatus;
        return static_cast<int>(g_probe);
    }
    g_probe = kParentValue;
    if (Wait(process::kInitPid) != -1 || Wait(GetPid()) != -1) {
        Print("check: waited for a non-child\n");
    } else if (!ChildBatch{}.run()) {
        Print("check: slots or isolation failed\n");
    } else if (!check_reuse()) {
        Print("check: reuse failed\n");
    } else if (!check_buffers()) {
        Print("check: buffer validation failed\n");
    } else {
        Print("check: ok\n");
        return 0;
    }
    return 1;
}
