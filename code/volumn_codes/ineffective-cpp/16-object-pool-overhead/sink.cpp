// Ineffective C++ 11 - 消费者单独放一个编译单元
//
// 如果编译器能看见函数体，它有可能连同无用的写入一起省掉分配。
// 实验中单独编译且不开 LTO，再检查循环里有没有调用 operator new。

#include "task.h"

void consume(Task* p, int t) {
    p->id = t;
}
