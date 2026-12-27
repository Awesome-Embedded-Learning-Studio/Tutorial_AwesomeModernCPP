#include "kernel/drivers/timer.hpp"

#include "kernel/device/rv64/cpu.hpp"
#include "kernel/drivers/console.hpp"
#include "kernel/drivers/timer_config.h"

void StartSlice() {
    const auto kDeadline = rv64::ReadTime() + timer::kSliceTicks;
    Require(rv64::Firmware(rv64::Service::kTime, kDeadline) == 0, "SBI TIME");
    rv64::EnableTimer();
}
