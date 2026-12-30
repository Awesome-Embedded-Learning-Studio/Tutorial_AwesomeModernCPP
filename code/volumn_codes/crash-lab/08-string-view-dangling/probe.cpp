// 06 - 两个小对照实验,crash.cpp 里没有它们的位置,单独放在这里
//
// 用法: ./probe sso [字节数]   看 string 把字符存在对象内部还是堆上
//       ./probe ref            const string& 绑定临时对象 与 string_view 接临时对象
//       放在同一个函数里

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>

// 阻止内联:GCC/Clang 用 __attribute__,MSVC 用 __declspec
#if defined(_MSC_VER)
#    define NOINLINE __declspec(noinline)
#else
#    define NOINLINE __attribute__((noinline))
#endif

// 和 crash.cpp 里同款的噪声函数,在栈上占一块地方
NOINLINE static long noise() {
    char buf[512];
    std::memset(buf, '#', sizeof buf);
    long sum = 0;
    for (char c : buf)
        sum += c;
    return sum;
}

static void run_sso(int n) {
    std::string owner(n, 'x');
    const char* chars = owner.data();
    const char* obj = reinterpret_cast<const char*>(&owner);
    std::printf("len=%-3d object at %p, chars at %p, %s\n", n, static_cast<void*>(&owner),
                static_cast<const void*>(chars),
                (chars >= obj && chars < obj + sizeof owner) ? "chars inside the object (stack)"
                                                             : "chars on the heap");
}

static void run_ref() {
    const std::string& ref = std::string("hi"); // 引用直接绑定临时对象,寿命被延长
    std::string_view sv = std::string("hi");    // 值类型,通过转换函数借来指针,寿命不延长
    noise();
    std::printf("const string& reads [%s]\n", ref.c_str());
    std::printf("string_view reads [%.*s]\n", static_cast<int>(sv.size()), sv.data());
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const char* mode = argc > 1 ? argv[1] : "sso";
    if (std::strcmp(mode, "ref") == 0) {
        run_ref();
    } else {
        run_sso(argc > 2 ? std::atoi(argv[2]) : 2);
    }
    return 0;
}
