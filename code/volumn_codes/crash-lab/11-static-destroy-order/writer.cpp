// 崩溃实验室 14 - 析构时写另一个全局对象的堆
//
// g_writer 的析构函数往 g_buf 的缓冲里写一个字节。它想的是「退出前把缓冲
// 标记成已处理」，没想过 g_buf 可能已经析构了。
//
// 分别构建:
//   g++ -std=c++17 -O0 -g -fsanitize=address buffer.cpp writer.cpp main.cpp -o order_a  # 不崩
//   g++ -std=c++17 -O0 -g -fsanitize=address writer.cpp buffer.cpp main.cpp -o order_b  #
//   heap-use-after-free
// 不开 ASAN 时两种顺序都退出码 0，悄悄写进已释放的堆。

#include <cstdio>
#include <string>

extern std::string g_buf;

struct Writer {
    ~Writer() {
        char* p = const_cast<char*>(g_buf.c_str());
        std::printf("writer dtor, writing to %p\n", static_cast<void*>(p));
        p[0] = '!';
        std::printf("writer done\n");
    }
};

Writer g_writer;
