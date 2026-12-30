// 06 - string_view 接了一个临时 string
//
// 崩溃诱因:等号右边造出来一个临时的 std::string,左边只用 string_view 借了它内部的那块
// 字符存储。整条语句结束的时候临时 string 被销毁,string_view 还指着原来的位置。
// 短字符串存在临时对象自己的栈空间里,长字符串存在堆上,两者的结局并不一样。
//
// 用法: ./crash short   短字符串,临时对象造在 main 自己的栈帧里
//       ./crash long    64 字节的长字符串,字符存在堆上
//       ./crash nested  短字符串,临时对象造在被调用函数的栈帧里

#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>

// 阻止内联:GCC/Clang 用 __attribute__,MSVC 用 __declspec
#if defined(_MSC_VER)
#    define NOINLINE __declspec(noinline)
#else
#    define NOINLINE __attribute__((noinline))
#endif

static void print_view(const char* tag, std::string_view sv) {
    std::printf("%s sv.data() = %p, sv.size() = %zu, sv = [", tag,
                static_cast<const void*>(sv.data()), sv.size());
    for (std::size_t i = 0; i < sv.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(sv[i]);
        std::printf("%c", (c >= 0x20 && c < 0x7f) ? static_cast<char>(c) : '?');
    }
    std::printf("]\n");
}

// 一段和本案无关的函数,用来在栈上占一块地方
NOINLINE static long noise() {
    char buf[512];
    std::memset(buf, '#', sizeof buf);
    long sum = 0;
    for (char c : buf)
        sum += c;
    return sum;
}

static void run_short() {
    std::string_view sv = std::string("hi"); // 临时 string,整条语句末尾销毁
    std::printf("temporary is gone\n");
    noise();
    print_view("after noise:", sv);
}

static void run_long() {
    std::string_view sv = std::string(64, 'L'); // 超过 15 字节,字符在堆上
    std::printf("temporary is gone\n");
    noise();
    print_view("after noise:", sv);
}

// 临时 string 造在 helper 的栈帧里,helper 一返回,它的栈帧就让给了后面的调用
NOINLINE static std::string_view make_view() {
    return std::string_view{std::string("hi")};
}

NOINLINE static long another_call() {
    char buf[512];
    std::memset(buf, '.', sizeof buf);
    long sum = 0;
    for (char c : buf)
        sum += c;
    return sum;
}

static void run_nested() {
    std::string_view sv = make_view();
    std::printf("helper has returned\n");
    another_call();
    print_view("after another call:", sv);
}

int main(int argc, char** argv) {
    // 禁用 stdout 缓冲,崩溃前的输出才能看到
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const char* mode = argc > 1 ? argv[1] : "short";
    if (std::strcmp(mode, "long") == 0) {
        run_long();
    } else if (std::strcmp(mode, "nested") == 0) {
        run_nested();
    } else {
        run_short();
    }
    std::printf("still running\n");
    return 0;
}
