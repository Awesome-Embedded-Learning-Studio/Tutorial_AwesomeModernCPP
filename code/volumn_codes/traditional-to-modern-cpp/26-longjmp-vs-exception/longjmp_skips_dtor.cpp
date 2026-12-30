// longjmp 跳回 setjmp 点，中间栈帧上的 C++ 对象析构不会被调用
// 这是 UB:longjmp 跨过了有非平凡析构的自动变量
#include <csetjmp>
#include <cstdio>
#include <string>

std::jmp_buf buf;

struct Guard {
    std::string name;
    explicit Guard(const char* n) : name(n) { std::printf("  construct %s\n", name.c_str()); }
    ~Guard() { std::printf("  destruct  %s\n", name.c_str()); }
};

void inner() {
    Guard g("inner");
    std::puts("  in inner, about to longjmp");
    std::longjmp(buf, 1); // 跳走，g 的析构不会被调
}

int main() {
    Guard outer("outer");
    if (setjmp(buf) == 0) {
        inner(); // 进去，longjmp 回来
        std::puts("  never printed");
    } else {
        std::puts("  back in main after longjmp");
    }
    std::puts("  main continues");
    return 0;
}
