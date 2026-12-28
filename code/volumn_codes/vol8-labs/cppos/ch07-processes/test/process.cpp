#include "kernel/process/process.hpp"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <vector>

#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"
#include "kernel/process/elf.hpp"
#include "kernel/process/process_config.h"
#include "test/check.hpp"

namespace {
void unpublished_process(Image image) {
    Processes         tasks;
    const std::string kTooLong(process::kNameSize, 'x');
    Check(tasks.spawn(image, nullptr, "") < 0);
    Check(tasks.spawn(image, "", "") < 0);
    Check(tasks.spawn(image, kTooLong.c_str(), "") < 0);
    Check(tasks.spawn({}, "no-image", "") < 0);
    Check(tasks.spawn(image, "no-args", nullptr) < 0);
    Check(tasks.next() == nullptr);
    Check(Pages::self().available() == memory::kPageCount);
    for (const auto& slot : tasks.entries()) {
        Check(slot.state == State::kFree && slot.pid == 0 && slot.name[0] == '\0');
        Check(slot.space.satp() == 0 && slot.context.pc == 0);
    }
    const std::string kLongest(process::kNameSize - 1, 'x');
    Check(tasks.spawn(image, kLongest.c_str(), "") == process::kInitPid);
    auto* task = tasks.next();
    Check(task != nullptr && task->name == kLongest);
    tasks.finish(*task);
}

/** @brief Fail each allocation in the middle of a load, then retry with the same slot. */
void rollback(Image image) {
    Processes tasks;
    Page*     held[memory::kPageCount];
    for (auto& page : held) {
        page = Pages::self().take();
        Check(page != nullptr);
    }
    for (size_t i = 0; i < memory::kPageCount; ++i) {
        const long kPid = tasks.spawn(image, "probe", "");
        if (kPid > 0) {
            Check(kPid == 1);
            tasks.finish(*tasks.next());
            Check(Pages::self().available() == i);
            for (; i < memory::kPageCount; ++i) {
                Check(Pages::self().release(held[i]));
            }
            return;
        }
        Check(Pages::self().available() == i && tasks.next() == nullptr);
        Check(Pages::self().release(held[i]));
    }
    Check(false);
}

void round_robin(Image image) {
    Processes  tasks;
    const long kFirst  = tasks.spawn(image, "one", "A");
    const long kSecond = tasks.spawn(image, "two", "B");
    Check(kFirst == process::kInitPid && kSecond > kFirst);
    auto* first = tasks.next();
    Check(first != nullptr && first->pid == kFirst);
    first->state = State::kReady;
    auto* second = tasks.next();
    Check(second != nullptr && second->pid == kSecond);
    Check(first->space.satp() != second->space.satp());
    tasks.finish(*second);
    Check(tasks.next() == first);
    tasks.finish(*first);
    Check(tasks.next() == nullptr);
}

void arguments(Image image) {
    Processes tasks;
    char      args[process::kArgumentSize + 1]{};
    memset(args, 'x', process::kArgumentSize);
    Check(tasks.spawn(image, "long", args) == -1);
    Check(Pages::self().available() == memory::kPageCount);
    args[process::kArgumentSize - 1] = 0;
    Check(tasks.spawn(image, "ok", args) == 1);
    auto* task = tasks.next();
    char  copy[process::kArgumentSize];
    Check(task->context.sp == task->context.args.first);
    Check(task->space.string(copy, task->context.sp, sizeof(copy)));
    Check(strcmp(copy, args) == 0);
    tasks.finish(*task);
}

/** @brief Destroy the source ELF before consulting the process's first instruction. */
void image_lifetime(Image image) {
    Processes     tasks;
    unsigned char expected = 0;
    {
        std::vector<unsigned char> buffer(image.data, image.data + image.size);
        const Image                kBorrowed{.data = buffer.data(), .size = buffer.size()};
        Executable                 plan{};
        Check(ParseElf(kBorrowed, plan));
        for (size_t i = 0; i < plan.count; ++i) {
            const auto& segment = plan.segments[i];
            if (plan.entry >= segment.address &&
                plan.entry - segment.address < segment.bytes.size) {
                expected = segment.bytes.data[plan.entry - segment.address];
            }
        }
        Check(tasks.spawn(kBorrowed, "copy", "") == 1);
    }
    auto*         task   = tasks.next();
    unsigned char actual = 0;
    Check(task != nullptr && task->space.read(&actual, task->context.pc, 1));
    Check(actual == expected);
    tasks.finish(*task);
}

}

int main(int argc, char* const argv[]) {
    Check(argc == 2);
    std::ifstream              input(argv[1], std::ios::binary);
    std::vector<unsigned char> bytes(std::istreambuf_iterator<char>{input}, {});
    Check(!bytes.empty());
    const Image kImage{.data = bytes.data(), .size = bytes.size()};
    unpublished_process(kImage);
    Check(Pages::self().available() == memory::kPageCount);
    rollback(kImage);
    Check(Pages::self().available() == memory::kPageCount);
    round_robin(kImage);
    Check(Pages::self().available() == memory::kPageCount);
    arguments(kImage);
    Check(Pages::self().available() == memory::kPageCount);
    image_lifetime(kImage);
    Check(Pages::self().available() == memory::kPageCount);
}
