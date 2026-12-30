// 04 - Double Free(同一块内存释放两次)
//
// 崩溃诱因:同一个地址被 delete 了两次。第一次 delete 把内存还给了堆管理器,
// 第二次 delete 把同一块内存再还一遍。依笔者读过的代码,手写成对的 delete 很少见,
// 常见的来路是两个对象都以为自己独占一块内存,析构时各释放一次。
//
// 用法: ./crash min   三行最小版(默认)
//       ./crash copy  浅拷贝:两个对象指向同一块内存

#include <cstdio>
#include <cstdlib>
#include <cstring>

// 程序自己不去读已释放的内存。想看堆管理器往里写了什么,用 GDB 在第二次释放之前
// 停下来执行 x/2gx p,做法见正文。

struct Session {
    char* name;

    explicit Session(const char* n) : name(new char[std::strlen(n) + 1]) { std::strcpy(name, n); }

    ~Session() {
        std::printf("~Session(%p): delete[] name = %p\n", static_cast<const void*>(this),
                    static_cast<const void*>(name));
        delete[] name;
    }
    // 没有写拷贝构造。编译器生成的那一份把 name 指针原样复制过去。
};

static void run_min() {
    int* p = new int(42);
    int* q = new int[4]; // 另一块落在同一个 tcache 桶里的堆内存,拿来和 p 作对比
    std::printf("allocated: p = %p, q = %p\n", static_cast<void*>(p), static_cast<void*>(q));

    delete[] q; // q 回到堆管理器手里
    delete p;   // 第一次释放 p,合法
    std::printf("freed once\n");

    std::printf("freeing again...\n");
    delete p; // 【崩溃点】第二次释放同一块内存
    std::printf("unreachable\n");
}

static void run_copy() {
    Session a("alice");
    {
        Session b = a; // 浅拷贝:a.name 和 b.name 是同一个地址
        std::printf("a.name = %p, b.name = %p\n", static_cast<void*>(a.name),
                    static_cast<void*>(b.name));
    } // b 离开作用域,析构函数把 name 释放了。a.name 从此悬垂,而 a 自己不知道。
    std::printf("leaving run_copy, a will be destroyed...\n");
    // 【崩溃点】run_copy 返回的时候 a 析构,把同一块内存再释放一次
}

int main(int argc, char** argv) {
    // 禁用 stdout 缓冲,崩溃前的输出才能看到
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const char* mode = argc > 1 ? argv[1] : "min";
    if (std::strcmp(mode, "copy") == 0) {
        run_copy();
    } else {
        run_min();
    }
    return 0;
}
