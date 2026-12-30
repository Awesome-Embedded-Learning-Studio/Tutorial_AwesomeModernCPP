#include "connection.h"

int main() {
    Connection c;
    c.send("hello"); // 顺序错了，编译器不报，运行时返回 false，没人检查
    c.connect("localhost");
    c.close();
    c.send("again"); // 关了再发，还是静默失败
    return 0;
}
