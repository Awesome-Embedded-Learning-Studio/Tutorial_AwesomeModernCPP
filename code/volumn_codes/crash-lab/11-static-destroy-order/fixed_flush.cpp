// 崩溃实验室 14 的修法三:析构函数什么都不做,收尾在 main 里显式调
//
// 收尾动作搬到 main 里显式调,那时所有全局对象都还活着。
// 析构函数只做清理自己资源的事,不碰任何别的对象。

#include <cstdio>
#include <string>

std::string g_buf = std::string(64, 'x');

struct Writer {
    bool pending = true;
    void flush() {
        if (pending) {
            const_cast<char*>(g_buf.c_str())[0] = '!';
            pending = false;
            std::printf("flushed, g_buf[0]=%c\n", g_buf[0]);
        }
    }
    ~Writer() = default;
};

Writer g_writer;

int main() {
    g_writer.flush();
    std::printf("main returning\n");
    return 0;
}
