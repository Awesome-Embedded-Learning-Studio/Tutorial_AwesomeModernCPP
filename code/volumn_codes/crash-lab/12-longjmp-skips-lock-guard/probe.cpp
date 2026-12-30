// 崩溃实验室 15 的对照:longjmp 到底跳没跳过析构
//
// ./probe   给 lock_guard 换成一个带打印的守卫对象,看 longjmp 之后析构函数跑没跑。
//           再对照异常:异常展开时析构跑了。

#include <csetjmp>
#include <cstdio>
#include <stdexcept>

struct Guard {
    const char* name;
    explicit Guard(const char* n) : name(n) { std::printf("%s: ctor\n", name); }
    ~Guard() { std::printf("%s: dtor\n", name); }
};

std::jmp_buf env;

void via_longjmp() {
    Guard g("longjmp guard");
    std::longjmp(env, 1);
}

void via_throw() {
    Guard g("throw guard");
    throw std::runtime_error("x");
}

int main() {
    std::printf("--- longjmp ---\n");
    if (setjmp(env) == 0)
        via_longjmp();
    std::printf("back from longjmp\n");

    std::printf("--- throw ---\n");
    try {
        via_throw();
    } catch (const std::runtime_error&) {
        std::printf("caught\n");
    }
    return 0;
}
