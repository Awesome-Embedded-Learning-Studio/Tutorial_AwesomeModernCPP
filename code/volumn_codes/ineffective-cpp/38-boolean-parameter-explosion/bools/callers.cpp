// 12 个调用点，每个一串布尔，读的人得数着对
#include "file.h"

int main() {
    open("a.txt", true, false, false, false, false, false); // 只读文本
    open("b.txt", false, true, false, false, false, false); // 只写文本
    open("c.txt", false, true, true, false, false, false);  // 追加
    open("d.bin", true, false, false, false, true, false);  // 只读二进制
    open("e.txt", true, true, false, true, false, false);   // 读写截断
    open("f.txt", false, true, false, true, false, true);   // 独占创建
    open("g.txt", true, false, false, false, false, false); // 只读文本
    open("h.txt", false, true, false, true, false, false);  // 写截断
    open("i.bin", false, true, false, false, true, false);  // 写二进制
    open("j.txt", true, true, false, false, false, false);  // 读写
    open("k.txt", true, false, false, false, true, false);  // 只读二进制
    open("l.txt", false, true, true, false, false, false);  // 追加
    return 0;
}
