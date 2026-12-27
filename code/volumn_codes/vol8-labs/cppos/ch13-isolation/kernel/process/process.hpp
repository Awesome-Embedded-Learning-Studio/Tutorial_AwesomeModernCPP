/** @file process.hpp
 *  @brief Single CPU process slots. Parents keep PIDs, never pointers to reusable slots. */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <array>

#include "kernel/device/rv64/trap.hpp"
#include "kernel/fs/fs_config.h"
#include "kernel/memory/space.hpp"
#include "kernel/process/elf.hpp"
#include "kernel/process/process_config.h"

enum class State : uint8_t {
    kFree,
    kReady,
    kRunning,
    kWaiting,
    kZombie,
    kReading,
};
struct Process {
    Space   space{};
    Context context{};
    long    pid         = 0;
    long    parent      = 0;
    long    waiting_for = 0;
    long    status      = 0;
    State   state       = State::kFree;
    char    name[fs::kNameSize]{};
};

class Processes {
public:
    /** @brief Commit the slot only after the whole image and stack are mapped. */
    [[nodiscard]] long        spawn(long parent, Image image, const char* name, const char* args);
    /** @brief Select the next ready process in round-robin order. */
    [[nodiscard]] Process*    next();
    /** @brief Deliver the result in a0 immediately or block the caller until exit. */
    void                      wait(Process& caller, long child);
    /** @brief Reclaim frames now. Retain only exit status for an interested parent. */
    void                      finish(Process& caller, long code);
    [[nodiscard]] const auto& entries() const { return slots_; }
    [[nodiscard]] Process*    reader();

private:
    [[nodiscard]] Process*                      find(long pid);
    std::array<Process, process::kProcessCount> slots_{};
    size_t                                      cursor_   = 0;
    long                                        next_pid_ = process::kInitPid;
};
