#pragma once

#include <stdint.h>

namespace rv64 {

enum class Service : uint8_t {
    kPutChar  = 1,
    kShutdown = 8,
};

extern "C" void WaitForInterrupt();

namespace detail {
extern "C" long EnvironmentCall(uintptr_t first, uintptr_t second, uintptr_t third,
                                uintptr_t number);
}

// 打印字符和关机都用传统 SBI 接口，至多传一个参数。
inline long Firmware(Service service, uintptr_t value = 0) {
    return detail::EnvironmentCall(value, 0, 0, static_cast<uintptr_t>(service));
}

}
