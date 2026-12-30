// 10 - 整数除法的几种结局
//
// 崩溃诱因:x86 的 idiv 指令在两种情况下触发 #DE(除法错误)，内核把它转成 SIGFPE:
// 除数是 0，或者商放不进目标寄存器。INT_MIN / -1 的商是 2^31，int 装不下，属于后一种。
// INT_MIN % -1 的商同样是 2^31，虽然余数本来应该是 0，CPU 也照样报错。
//
// 用法: ./crash div0     INT_MIN / 0
//       ./crash minm1    INT_MIN / -1
//       ./crash modm1    INT_MIN % -1
//       ./crash zeromod  INT_MIN % 0
//       ./crash float    浮点除以零、零除以零
//       ./crash fine     普通的 INT_MAX / 1

#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>

int main(int argc, char** argv) {
    // 禁用 stdout 缓冲，崩溃前的输出才能看到
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    // 用 volatile 挡住编译期折叠，让除法真的发生在运行期
    volatile int zero = 0;
    volatile int mone = -1;
    volatile int mn = INT_MIN;
    volatile int mx = INT_MAX;
    volatile int one = 1;

    const char* mode = argc > 1 ? argv[1] : "div0";
    if (std::strcmp(mode, "div0") == 0) {
        std::printf("INT_MIN / 0 ...\n");
        std::printf("result = %d\n", mn / zero); // 【崩溃点】除数是 0
    } else if (std::strcmp(mode, "minm1") == 0) {
        std::printf("INT_MIN / -1 ...\n");
        std::printf("result = %d\n", mn / mone); // 【崩溃点】商是 2^31，放不进 int
    } else if (std::strcmp(mode, "modm1") == 0) {
        std::printf("INT_MIN %% -1 ...\n");
        std::printf("result = %d\n", mn % mone); // 【崩溃点】取余也要先算那个放不下的商
    } else if (std::strcmp(mode, "zeromod") == 0) {
        std::printf("INT_MIN %% 0 ...\n");
        std::printf("result = %d\n", mn % zero); // 【崩溃点】对 0 取余
    } else if (std::strcmp(mode, "float") == 0) {
        volatile double dz = 0.0;
        volatile double dnum = 1.0;
        std::printf("1.0 / 0.0 = %f\n", dnum / dz);
        std::printf("0.0 / 0.0 = %f\n", dz / dz);
        std::printf("floating point division by zero does not trap here\n");
    } else {
        std::printf("INT_MAX / 1 ...\n");
        std::printf("result = %d\n", mx / one);
        std::printf("nothing wrong with this one\n");
    }
    return 0;
}
