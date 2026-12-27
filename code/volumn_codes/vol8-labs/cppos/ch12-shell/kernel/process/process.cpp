#include "kernel/process/process.hpp"

#include <stddef.h>
#include <stdint.h>

#include <limits>
#include <utility>

#include "kernel/process/elf.hpp"
#include "kernel/process/load.hpp"
#include "kernel/process/process_config.h"

namespace {
/** @brief Build privately. A failed step never publishes a partially initialized process. */
class ProcessBuilder {
public:
    ProcessBuilder(long pid, long parent) : pending_{.pid = pid, .parent = parent} {}

    ProcessBuilder& named(const char* name) {
        if (stage_ != Stage::kEmpty || !name || *name == '\0') {
            return reject();
        }
        for (size_t i = 0; i < sizeof(pending_.name); ++i) {
            pending_.name[i] = name[i];
            if (name[i] == '\0') {
                stage_ = Stage::kNamed;
                return *this;
            }
        }
        return reject();
    }

    ProcessBuilder& load(Image image, const char* args) {
        if (stage_ != Stage::kNamed || !LoadUser(pending_.space, pending_.context, image, args)) {
            return reject();
        }
        stage_ = Stage::kLoaded;
        return *this;
    }

    [[nodiscard]] bool publish(Process& slot) {
        if (stage_ != Stage::kLoaded || slot.state != State::kFree) {
            return false;
        }
        slot       = std::move(pending_);
        slot.state = State::kReady;
        stage_     = Stage::kPublished;
        return true;
    }

private:
    enum class Stage : uint8_t {
        kEmpty,
        kNamed,
        kLoaded,
        kPublished,
        kRejected,
    };
    ProcessBuilder& reject() {
        stage_ = Stage::kRejected;
        return *this;
    }
    Process pending_;
    Stage   stage_ = Stage::kEmpty;
};
}

Process* Processes::find(long pid) {
    for (auto& slot : slots_) {
        if (slot.state != State::kFree && slot.pid == pid) {
            return &slot;
        }
    }
    return nullptr;
}

long Processes::spawn(long parent, Image image, const char* name, const char* args) {
    const auto* owner = find(parent);
    if ((parent != process::kNoParent && (!owner || owner->state != State::kRunning)) ||
        next_pid_ == std::numeric_limits<long>::max()) {
        return -1;
    }
    for (auto& slot : slots_) {
        if (slot.state == State::kFree) {
            const bool kPublished =
                ProcessBuilder{next_pid_, parent}.named(name).load(image, args).publish(slot);
            return kPublished ? next_pid_++ : -1;
        }
    }
    return -1;
}

Process* Processes::next() {
    for (size_t i = 0; i < slots_.size(); ++i) {
        auto& slot = slots_[cursor_];
        cursor_    = (cursor_ + 1) % slots_.size();
        if (slot.state == State::kReady) {
            slot.state = State::kRunning;
            return &slot;
        }
    }
    return nullptr;
}

Process* Processes::reader() {
    for (size_t i = 0; i < slots_.size(); ++i) {
        auto& slot = slots_[(cursor_ + i) % slots_.size()];
        if (slot.state == State::kReading) {
            return &slot;
        }
    }
    return nullptr;
}

void Processes::wait(Process& caller, long child) {
    auto* target = find(child);
    if (!target || target->parent != caller.pid) {
        caller.context.args.first = UINTPTR_MAX;
    } else if (target->state == State::kZombie) {
        caller.context.args.first = target->status;
        target->state             = State::kFree;
    } else {
        caller.waiting_for = child;
        caller.state       = State::kWaiting;
    }
}

void Processes::finish(Process& caller, long code) {
    caller.space.reset();
    for (auto& child : slots_) {
        if (child.state != State::kFree && child.parent == caller.pid) {
            child.parent = process::kNoParent;
            if (child.state == State::kZombie) {
                child.state = State::kFree;
            }
        }
    }
    auto* parent = find(caller.parent);
    if (parent && parent->state == State::kWaiting && parent->waiting_for == caller.pid) {
        parent->context.args.first = code;
        parent->waiting_for        = 0;
        parent->state              = State::kReady;
    } else if (parent) {
        caller.status = code;
        caller.state  = State::kZombie;
        return;
    }
    caller.state = State::kFree;
}
