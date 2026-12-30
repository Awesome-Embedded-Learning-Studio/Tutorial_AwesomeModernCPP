#include "connection.h"

int main() {
    Connection c;
    // c.send("hello");        // 编不过:Connection 没有 send
    auto conn = c.connect("localhost");
    conn.send("hello");
    conn.close();
    // conn.send("again");     // 编不过(语义上):close 之后的 Connected 不该再用
    return 0;
}
