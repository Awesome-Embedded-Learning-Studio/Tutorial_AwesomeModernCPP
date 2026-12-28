#pragma once

#include "kernel/process/process.hpp"

/** @brief One single-hart kernel owns all process slots. */
class Kernel {
public:
    /** @brief Start the initial program and run until every process has exited. */
    void run(const char* initial);

private:
    [[nodiscard]] long spawn(const Process& caller);
    void               system_call(Process& caller);
    void               run_slice(Process& current);

    Processes tasks_;
};
