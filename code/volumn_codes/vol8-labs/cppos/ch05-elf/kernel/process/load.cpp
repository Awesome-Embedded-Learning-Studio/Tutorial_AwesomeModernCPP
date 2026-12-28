#include "kernel/process/load.hpp"

#include <stddef.h>

#include <algorithm>
#include <utility>

#include "kernel/device/rv64/trap.hpp"
#include "kernel/memory/page_config.h"
#include "kernel/memory/space.hpp"
#include "kernel/process/elf.hpp"
#include "kernel/process/process_config.h"

namespace {
bool map_segment(Space& space, const Segment& segment) {
    Access mode = Access::kRead;
    if (segment.executable) {
        mode = Access::kExecute;
    } else if (segment.writable) {
        mode = Access::kWrite;
    }
    for (size_t offset = 0; offset < segment.memory_size; offset += memory::kPageSize) {
        const size_t kLeft = offset < segment.bytes.size ? segment.bytes.size - offset : 0;
        const auto*  data  = kLeft == 0 ? nullptr : segment.bytes.data + offset;
        if (!space.map(segment.address + offset, mode, data, std::min(kLeft, memory::kPageSize))) {
            return false;
        }
    }
    return true;
}

bool map_stack(Space& space, Context& context, const char* args) {
    static_assert(process::kArgumentSize % memory::kStackAlignment == 0);
    static_assert(process::kArgumentSize <= memory::kStackPages * memory::kPageSize);
    size_t length = 0;
    while (length < process::kArgumentSize && args[length] != '\0') {
        ++length;
    }
    if (length == process::kArgumentSize) {
        return false;
    }
    for (size_t page = 1; page <= memory::kStackPages; ++page) {
        if (!space.map(memory::kUserTop - (page * memory::kPageSize), Access::kWrite)) {
            return false;
        }
    }
    context.sp         = memory::kUserTop - process::kArgumentSize;
    context.args.first = context.sp;
    return space.write(context.sp, args, length + 1);
}
}

bool LoadUser(Space& space, Context& context, Image image, const char* args) {
    Executable plan{};
    Space      pending;
    if (!args || space.satp() != 0 || !ParseElf(image, plan) || !pending.create()) {
        return false;
    }
    for (size_t i = 0; i < plan.count; ++i) {
        if (!map_segment(pending, plan.segments[i])) {
            return false;
        }
    }
    Context initial{};
    initial.pc = plan.entry;
    if (!map_stack(pending, initial, args)) {
        return false;
    }
    space   = std::move(pending);
    context = initial;
    return true;
}
