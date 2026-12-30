// 崩溃实验室 21 的对照:栈上限和数组大小的关系
//
// ./probe n   开 n MB 的局部数组，碰一下第一个字节
//             ./probe 7 活着，./probe 9 崩，分界线在 ulimit -s 附近
//             编译时 g++ 会对超过 8 KB 的局部变量报 -Wframe-larger-than（如果加了）

#include <cstdio>
#include <cstdlib>

int main(int argc, char** argv) {
    int mb = argc > 1 ? std::atoi(argv[1]) : 1;
    char buf[mb * 1024 * 1024]; // VLA，大小运行期定
    buf[0] = 1;
    std::printf("%d MB ok, buf[0]=%d\n", mb, buf[0]);
    return 0;
}
