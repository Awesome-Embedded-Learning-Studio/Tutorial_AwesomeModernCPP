// 10 - 字面量除法的对照实验,crash.cpp 里没有它的位置,单独放在这里
//
// 用法: ./literal [mode]
//   mode 0: INT_MIN / -1   (除数是字面量)   -O0 和 -O2 下都不崩,结果是一个错的 INT_MIN
//   mode 1: INT_MIN / mone (除数是变量)     崩,退出码 136
//   mode 2: INT_MIN / zero (除数是变量)     崩,退出码 136
//   mode 3: INT_MIN % -1   (除数是字面量)   不崩,结果是 0
//
// 被除数用 volatile 挡住编译期折叠,让除法真的在运行的时候发生。

#include <climits>
#include <cstdio>
#include <cstdlib>

int main(int argc, char** argv) {
    volatile int mn = INT_MIN;
    volatile int mone = -1;
    volatile int zero = 0;
    const int mode = argc > 1 ? std::atoi(argv[1]) : 0;
    switch (mode) {
        case 0:
            std::printf("literal -1:      r = %d\n", mn / -1);
            break;
        case 1:
            std::printf("variable -1:     r = %d\n", mn / mone);
            break;
        case 2:
            std::printf("variable 0:      r = %d\n", mn / zero);
            break;
        case 3:
            std::printf("literal %% -1:     r = %d\n", mn % -1);
            break;
    }
    return 0;
}
