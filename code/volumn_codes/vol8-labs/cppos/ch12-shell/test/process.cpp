#include "kernel/process/process.hpp"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <vector>

#include "kernel/fs/fs_config.h"
#include "kernel/memory/page_config.h"
#include "kernel/memory/pages.hpp"
#include "kernel/process/elf.hpp"
#include "kernel/process/process_config.h"
#include "test/check.hpp"

namespace {
void unpublished_process(Image image) {
    Processes         tasks;
    const std::string kTooLong(fs::kNameSize, 'x');
    Check(tasks.spawn(process::kNoParent, image, nullptr, "") < 0);
    Check(tasks.spawn(process::kNoParent, image, "", "") < 0);
    Check(tasks.spawn(process::kNoParent, image, kTooLong.c_str(), "") < 0);
    Check(tasks.spawn(process::kNoParent, {}, "no-image", "") < 0);
    Check(tasks.spawn(process::kNoParent, image, "no-args", nullptr) < 0);
    Check(tasks.next() == nullptr);
    Check(Pages::self().available() == memory::kPageCount);
    for (const auto& slot : tasks.entries()) {
        Check(slot.state == State::kFree && slot.pid == 0 && slot.name[0] == '\0');
        Check(slot.space.satp() == 0 && slot.context.pc == 0);
    }
    const std::string kLongest(fs::kNameSize - 1, 'x');
    Check(tasks.spawn(process::kNoParent, image, kLongest.c_str(), "") == process::kInitPid);
    auto* task = tasks.next();
    Check(task != nullptr && task->name == kLongest);
    tasks.finish(*task, 0);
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
        const long kPid = tasks.spawn(0, image, "probe", "");
        if (kPid > 0) {
            Check(kPid == 1);
            tasks.finish(*tasks.next(), 0);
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

void lifecycle(Image image) {
    Processes tasks;
    Check(tasks.spawn(0, {}, "bad", "") == -1);
    Check(tasks.spawn(0, image, "parent", "") == 1);
    auto* parent = tasks.next();
    Check(parent != nullptr && parent->pid == 1);
    const size_t     kBaseline    = Pages::self().available();
    constexpr size_t kReuseRounds = 100;
    constexpr long   kStatus      = 37;
    for (size_t i = 0; i < kReuseRounds; ++i) {
        const long kChild = tasks.spawn(1, image, "child", "arg");
        Check(kChild > 1);
        if (i % 2 == 0) {
            tasks.wait(*parent, kChild);
            Check(parent->state == State::kWaiting);
        } else {
            parent->state = State::kReady;
        }
        auto* child = tasks.next();
        Check(child != nullptr && child->pid == kChild);
        tasks.finish(*child, kStatus);
        Check(tasks.next() == parent);
        if (i % 2 != 0) {
            tasks.wait(*parent, kChild);
        }
        Check(parent->context.args.first == kStatus && Pages::self().available() == kBaseline);
        tasks.wait(*parent, kChild);
        Check(parent->context.args.first == UINTPTR_MAX);
    }
    const long kFirst  = tasks.spawn(1, image, "first", "");
    const long kSecond = tasks.spawn(1, image, "second", "");
    Check(kFirst > 1 && kSecond > kFirst);
    parent->state = State::kReady;
    tasks.finish(*tasks.next(), 0);
    auto* orphan = tasks.next();
    Check(orphan != nullptr && orphan->pid == kSecond);
    orphan->state = State::kReady;
    Check(tasks.next() == parent);
    tasks.finish(*parent, 0);
    Check(tasks.next() == orphan && orphan->parent == 0);
    tasks.finish(*orphan, 0);
    for (const auto& slot : tasks.entries()) {
        Check(slot.state == State::kFree);
    }
}

void wait_order(Image image) {
    Processes tasks;
    Check(tasks.spawn(0, image, "parent", "") == 1);
    auto*      parent  = tasks.next();
    const long kFirst  = tasks.spawn(1, image, "a", "");
    const long kSecond = tasks.spawn(1, image, "b", "");
    tasks.wait(*parent, kSecond);
    auto* first = tasks.next();
    Check(first->pid == kFirst);
    tasks.finish(*first, 11);
    Check(parent->state == State::kWaiting && first->state == State::kZombie);
    auto* second = tasks.next();
    Check(second->pid == kSecond);
    tasks.finish(*second, 22);
    Check(tasks.next() == parent && parent->context.args.first == 22);
    tasks.wait(*parent, kFirst);
    Check(parent->context.args.first == 11);
    const long kNew = tasks.spawn(1, image, "new", "");
    Check(kNew > kSecond);
    tasks.wait(*parent, kFirst);
    Check(parent->context.args.first == UINTPTR_MAX && parent->state == State::kRunning);
    tasks.finish(*parent, 0);
    tasks.finish(*tasks.next(), 0);
}

void arguments(Image image) {
    Processes tasks;
    char      args[process::kArgumentSize + 1]{};
    memset(args, 'x', process::kArgumentSize);
    Check(tasks.spawn(0, image, "long", args) == -1);
    Check(Pages::self().available() == memory::kPageCount);
    args[process::kArgumentSize - 1] = 0;
    Check(tasks.spawn(0, image, "ok", args) == 1);
    auto* task = tasks.next();
    char  copy[process::kArgumentSize];
    Check(task->context.sp == task->context.args.first);
    Check(task->space.string(copy, task->context.sp, sizeof(copy)));
    Check(strcmp(copy, args) == 0);
    tasks.finish(*task, 0);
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
        Check(tasks.spawn(0, kBorrowed, "copy", "") == 1);
    }
    auto*         task   = tasks.next();
    unsigned char actual = 0;
    Check(task != nullptr && task->space.read(&actual, task->context.pc, 1));
    Check(actual == expected);
    tasks.finish(*task, 0);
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
    lifecycle(kImage);
    Check(Pages::self().available() == memory::kPageCount);
    wait_order(kImage);
    Check(Pages::self().available() == memory::kPageCount);
    arguments(kImage);
    Check(Pages::self().available() == memory::kPageCount);
    image_lifetime(kImage);
    Check(Pages::self().available() == memory::kPageCount);
}
