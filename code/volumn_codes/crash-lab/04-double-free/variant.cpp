// 04 - Double Free 的两个变体实验
//
// 用法: ./variant bypass  释放后改掉 glibc 写进块里的记号,再释放一次
//       ./variant large   换一块 2048 字节的内存,再释放两次
//       ./variant size N  换一块 N 字节的内存,再释放两次,用来找 tcache 的大小分界
//
// 两个实验都只针对 glibc 的实现细节,C++ 标准对已释放内存的内容没有任何规定。

#include <cstdio>
#include <cstdlib>
#include <cstring>

// 只打印 p 指向的内存里第 9 到第 16 个字节,也就是 glibc 存放 key 的位置。
// 读已释放的内存本身就是未定义行为,这里只是借它观察,正式代码不要这么写。
static void print_key(const char* tag, const void* p) {
    const auto* b = static_cast<const unsigned char*>(p);
    std::printf("%s %p:", tag, p);
    for (int i = 0; i < 8; ++i)
        std::printf(" %02x", b[i + 8]);
    std::printf("\n");
}

static void run_bypass() {
    // 分配 16 个字节,读第 9 到第 16 个字节不会越界
    int* p = new int[4];
    delete[] p;
    print_key("key after free:  ", p);

    // glibc 在块的第 2 个 8 字节里存了一个 key。把 key 抹成 0,
    // 堆管理器就认不出这块内存已经在空闲链表里了。
    reinterpret_cast<void**>(p)[1] = nullptr;
    print_key("key cleared:     ", p);

    std::printf("freeing again...\n");
    delete[] p; // 这次 glibc 没有报 double free
    std::printf("freed twice without a word\n");

    // 同一块内存现在在空闲链表里挂了两次,连续两次 new 会拿到同一个地址
    int* x = new int(1);
    int* y = new int(2);
    std::printf("x = %p, y = %p\n", static_cast<void*>(x), static_cast<void*>(y));
    std::printf("*x = %d, *y = %d\n", *x, *y);
}

static void run_size(std::size_t n) {
    // tcache 只收 1032 字节以内的申请(64 位 glibc,默认 64 个桶),再大的走另一条路。
    char* q = new char[n];
    std::printf("block of %zu bytes at %p\n", n, static_cast<void*>(q));
    delete[] q;
    std::printf("freed once\n");
    delete[] q; // 【崩溃点】
    std::printf("unreachable\n");
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const char* mode = argc > 1 ? argv[1] : "bypass";
    if (std::strcmp(mode, "large") == 0) {
        run_size(2048);
    } else if (std::strcmp(mode, "size") == 0 && argc > 2) {
        run_size(std::strtoul(argv[2], nullptr, 10));
    } else {
        run_bypass();
    }
    return 0;
}
