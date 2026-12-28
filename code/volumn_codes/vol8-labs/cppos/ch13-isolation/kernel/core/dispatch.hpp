#pragma once

#include "kernel/fs/ramfs.hpp"
#include "kernel/process/process.hpp"

/** @brief One single-hart kernel owns the file images and all process slots. */
class Kernel {
public:
    /** @brief Start the initial program and run until every process has exited. */
    void run(const char* initial);

private:
    void               mount_programs();
    [[nodiscard]] long spawn(const Process& caller);
    void               system_call(Process& caller);
    void               run_slice(Process& current);
    void               poll_console();

    RamFs     files_;
    Processes tasks_;
};
