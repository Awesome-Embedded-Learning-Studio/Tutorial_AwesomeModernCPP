/** @brief Shell input lengths exclude the terminating NUL. */
#pragma once

#include <stddef.h>

#include "kernel/fs/fs_config.h"
#include "kernel/process/process_config.h"

namespace shell {
inline constexpr size_t kNameLimit = fs::kNameSize - 1;
inline constexpr size_t kArgsLimit = process::kArgumentSize - 1;
inline constexpr size_t kLineLimit = kNameLimit + 1 + kArgsLimit;
inline constexpr char   kDelete    = '\x7f';
}
