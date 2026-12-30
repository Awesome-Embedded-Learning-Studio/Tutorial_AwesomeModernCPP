// 05 - unique_ptr<T> 管住了 new T[n]
//
// 崩溃诱因:数组用 new T[n] 分配,却交给 unique_ptr<T> 保管。它析构时执行的是
// delete ptr,而数组那块内存的起点并不是 ptr:带析构函数的元素类型,前面还多 8 个
// 字节记录元素个数。另外,delete 只析构了一个元素。
//
// 用法: ./crash widget  元素带析构函数(默认)
//       ./crash int     元素是平凡的 int

#include <cstdio>
#include <memory>

struct Widget {
    int value;

    explicit Widget(int v) : value(v) {
        std::printf("  Widget(%d) constructed at %p\n", value, static_cast<void*>(this));
    }

    ~Widget() { std::printf("  ~Widget(%d) destroyed at %p\n", value, static_cast<void*>(this)); }
};

static void run_widget() {
    std::printf("new Widget[3]\n");
    std::unique_ptr<Widget> p{new Widget[3]{Widget{1}, Widget{2}, Widget{3}}}; // 少了 []
    std::printf("p.get() = %p\n", static_cast<void*>(p.get()));
    std::printf("leaving scope, the unique_ptr will do its delete...\n");
    // 【崩溃点】离开作用域:~unique_ptr 执行 delete p.get()
}

static void run_int() {
    std::printf("new int[4]\n");
    std::unique_ptr<int> p{new int[4]{1, 2, 3, 4}}; // 同样少了 [],同样属于未定义行为
    std::printf("p.get() = %p, *p = %d\n", static_cast<void*>(p.get()), *p);
    std::printf("leaving scope, the unique_ptr will do its delete...\n");
    // int 没有析构函数,数组前面没有那 8 个字节,释放的地址恰好对得上
}

int main(int argc, char** argv) {
    // 禁用 stdout 缓冲,崩溃前的输出才能看到
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const char* mode = argc > 1 ? argv[1] : "widget";
    if (mode[0] == 'i') {
        run_int();
        // 作用域结束以后再分配几次,看看程序是不是跟没事一样
        for (int i = 0; i < 3; ++i) {
            int* q = new int(i);
            std::printf("  later new int(%d) at %p\n", i, static_cast<void*>(q));
            delete q;
        }
        std::printf("still running, exit code will be 0\n");
    } else {
        run_widget();
    }
    return 0;
}
