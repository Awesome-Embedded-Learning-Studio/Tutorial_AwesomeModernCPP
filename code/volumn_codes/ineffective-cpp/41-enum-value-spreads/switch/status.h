#pragma once
// Ineffective C++ 41 - 新增一个枚举值，要改十几个地方
//
// Status 有四个值，项目里十几处 switch 各自处理。新增一个 Timeout，
// 每处 switch 都得加 case，漏一处就是运行时走到 default 的 bug。
#include <cstdio>
#include <string>

enum class Status { Ok, NotFound, Permission, Corrupt };

inline std::string to_string(Status s) {
    switch (s) {
        case Status::Ok:
            return "Ok";
        case Status::NotFound:
            return "NotFound";
        case Status::Permission:
            return "Permission";
        case Status::Corrupt:
            return "Corrupt";
    }
    return "?";
}
inline bool is_retryable(Status s) {
    switch (s) {
        case Status::NotFound:
            return false;
        case Status::Permission:
            return false;
        case Status::Corrupt:
            return true;
        case Status::Ok:
            return false;
    }
    return false;
}
inline int http_code(Status s) {
    switch (s) {
        case Status::Ok:
            return 200;
        case Status::NotFound:
            return 404;
        case Status::Permission:
            return 403;
        case Status::Corrupt:
            return 422;
    }
    return 500;
}
inline bool log_it(Status s) {
    switch (s) {
        case Status::Ok:
            return false;
        case Status::NotFound:
        case Status::Permission:
        case Status::Corrupt:
            return true;
    }
    return true;
}
