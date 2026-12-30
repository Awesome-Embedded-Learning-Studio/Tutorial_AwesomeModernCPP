// 崩溃实验室 14 的修法一(错):被依赖的一方改成函数内静态局部变量
//
// 想法是 buf() 在 main 里第一次调用时构造,析构登记晚于 g_writer,能活得比 g_writer 久。
// 实测不行:静态局部变量的析构通过 atexit 登记,发生在 main 里第一次调用时;
// g_writer 的析构在 main 之前的静态初始化阶段就经 __cxa_atexit 登记了。exit
// 按登记逆序跑,晚登记的先析构, buf() 反而比 g_writer 先死。开 ASAN 照样报 heap-use-after-free。
// 保留这个文件是为了让读者亲手复现「看起来对、实际错」的修法。

#include <cstdio>
#include <string>

std::string& buf() {
    static std::string s = std::string(64, 'x');
    return s;
}

struct Writer {
    ~Writer() {
        char* p = const_cast<char*>(buf().c_str());
        p[0] = '!';
        std::printf("writer done, buf[0]=%c\n", p[0]);
    }
};

Writer g_writer;

int main() {
    std::printf("main returning, buf[0]=%c\n", buf()[0]);
    return 0;
}
