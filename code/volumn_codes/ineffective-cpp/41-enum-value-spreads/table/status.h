#pragma once
// Ineffective C++ 41 的修法 - 枚举的属性集中成一张表，新增枚举值只改表
#include <array>
#include <cstdio>

enum class Status { Ok, NotFound, Permission, Corrupt, Count };

struct StatusInfo {
    const char* name;
    int http_code;
    bool retryable;
    bool log;
};

inline constexpr std::array<StatusInfo, static_cast<size_t>(Status::Count)> kStatus = {{
    {"Ok", 200, false, false},
    {"NotFound", 404, false, true},
    {"Permission", 403, false, true},
    {"Corrupt", 422, true, true},
}};

inline const StatusInfo& info(Status s) {
    return kStatus[static_cast<size_t>(s)];
}
