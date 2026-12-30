// 07 - 范围 for 循环里 push_back
//
// 崩溃诱因:范围 for 在循环开始之前就把 begin 和 end 存了下来,循环体里的 push_back
// 一旦引起扩容,旧缓冲区被释放,那两个迭代器和循环变量引用就全部悬垂。
//
// 用法: ./crash grow     容量刚好用完,push_back 引起扩容(默认)
//       ./crash roomy    循环前预留了容量,push_back 不扩容
//       ./crash index    对照:按下标遍历,每轮重新读 size()

#include <cstdio>
#include <cstring>
#include <vector>

static void run_grow() {
    std::vector<int> v{1, 2, 3}; // size 和 capacity 都是 3,再来一个就要扩容
    std::printf("before: size=%zu capacity=%zu data=%p\n", v.size(), v.capacity(),
                static_cast<void*>(v.data()));
    int round = 0;
    for (auto& x : v) {
        ++round;
        std::printf("round %d: &x = %p, x = %d (size=%zu capacity=%zu data=%p)\n", round,
                    static_cast<void*>(&x), x, v.size(), v.capacity(),
                    static_cast<void*>(v.data()));
        if (x == 1) {
            v.push_back(4); // 扩容:旧缓冲区释放,x 和循环里存下的 end 都悬垂
        }
    }
    std::printf("after: size=%zu, elements are", v.size());
    for (int e : v)
        std::printf(" %d", e);
    std::printf("\n");
}

static void run_roomy() {
    std::vector<int> v{1, 2, 3};
    v.reserve(10); // 容量够用,后面的 push_back 不扩容
    std::printf("before: size=%zu capacity=%zu data=%p\n", v.size(), v.capacity(),
                static_cast<void*>(v.data()));
    int round = 0;
    for (auto& x : v) {
        ++round;
        std::printf("round %d: &x = %p, x = %d (size=%zu)\n", round, static_cast<void*>(&x), x,
                    v.size());
        if (x == 1) {
            v.push_back(4); // 不扩容,但循环里存下的 end 还是原来那个
        }
    }
    std::printf("after: size=%zu, elements are", v.size());
    for (int e : v)
        std::printf(" %d", e);
    std::printf("\n");
}

static void run_index() {
    std::vector<int> v{1, 2, 3};
    for (std::size_t i = 0; i < v.size(); ++i) { // 每一轮都重新读 size()
        std::printf("index %zu: v[i] = %d\n", i, v[i]);
        if (v[i] == 1) {
            v.push_back(4);
        }
    }
    std::printf("after: size=%zu, elements are", v.size());
    for (int e : v)
        std::printf(" %d", e);
    std::printf("\n");
}

int main(int argc, char** argv) {
    // 禁用 stdout 缓冲,崩溃前的输出才能看到
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const char* mode = argc > 1 ? argv[1] : "grow";
    if (std::strcmp(mode, "roomy") == 0) {
        run_roomy();
    } else if (std::strcmp(mode, "index") == 0) {
        run_index();
    } else {
        run_grow();
    }
    return 0;
}
