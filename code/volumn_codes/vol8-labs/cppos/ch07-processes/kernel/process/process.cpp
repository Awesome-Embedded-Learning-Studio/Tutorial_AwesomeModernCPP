#include "kernel/process/process.hpp"

#include <stddef.h>
#include <stdint.h>

#include <limits>
#include <utility>

#include "kernel/process/elf.hpp"
#include "kernel/process/load.hpp"

namespace {
/** @brief Build privately. A failed step never publishes a partially initialized process. */
class ProcessBuilder {
public:
    explicit ProcessBuilder(long pid) : pending_{.pid = pid} {}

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

long Processes::spawn(Image image, const char* name, const char* args) {
    if (next_pid_ == std::numeric_limits<long>::max()) {
        return -1;
    }
    for (auto& slot : slots_) {
        if (slot.state == State::kFree) {
            const bool kPublished =
                ProcessBuilder{next_pid_}.named(name).load(image, args).publish(slot);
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

void Processes::finish(Process& caller) {
    caller.space.reset();
    caller.state = State::kFree;
}
