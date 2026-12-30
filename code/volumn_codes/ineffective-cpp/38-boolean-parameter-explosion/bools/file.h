#pragma once
// Ineffective C++ 38 - open(true, false, true, false)，四个布尔参数
//
// 写这个函数的人当时只想要「只读/读写」和「文本/二进制」两个开关，可后来一个一个加，
// 变成 open(read, write, append, truncate, binary, exclusive)。
// 每个调用方一串 true false，读的人不知道第几个是什么，编的人把 true false 顺序写反了编译器也不报。
// 现在要加一种打开模式「不存在就创建」(create)，六个布尔变七个，每个调用点都得改。
#include <cstdio>
#include <string>

struct File {
    bool opened = false;
};

// 参数顺序:read, write, append, truncate, binary, exclusive
inline File open(const std::string& path, bool read, bool write, bool append, bool truncate,
                 bool binary, bool exclusive) {
    File f;
    f.opened = (read || write) && !(read && exclusive);
    std::printf("open %s: r=%d w=%d a=%d t=%d b=%d x=%d\n", path.c_str(), read, write, append,
                truncate, binary, exclusive);
    return f;
}
