// 崩溃实验室 14 - 全局对象的析构顺序
//
// 这个翻译单元里有一个全局 string g_buf，64 个字符，超出 SSO 一定在堆上。
// 它的析构函数在 main 返回之后、exit 里面跑，跑完那块堆就还给了 allocator。
// 谁先析构，由链接命令里两个 .o 的先后决定，和构造顺序正好反过来。

#include <string>

std::string g_buf = std::string(64, 'x');
