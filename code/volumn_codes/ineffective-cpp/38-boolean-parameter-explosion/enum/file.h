#pragma once
// Ineffective C++ 38 的修法 - 位掩码枚举，调用点写名字
#include <cstdio>
#include <string>

struct File {
    bool opened = false;
};

enum class OpenMode : unsigned {
    none = 0,
    read = 1 << 0,
    write = 1 << 1,
    append = 1 << 2,
    truncate = 1 << 3,
    binary = 1 << 4,
    exclusive = 1 << 5,
};
constexpr OpenMode operator|(OpenMode a, OpenMode b) {
    return static_cast<OpenMode>(static_cast<unsigned>(a) | static_cast<unsigned>(b));
}
constexpr bool has(OpenMode m, OpenMode f) {
    return (static_cast<unsigned>(m) & static_cast<unsigned>(f)) != 0;
}

inline File open(const std::string& path, OpenMode mode) {
    File f;
    f.opened = (has(mode, OpenMode::read) || has(mode, OpenMode::write)) &&
               !(has(mode, OpenMode::read) && has(mode, OpenMode::exclusive));
    std::printf("open %s: mode=0x%x\n", path.c_str(), static_cast<unsigned>(mode));
    return f;
}
