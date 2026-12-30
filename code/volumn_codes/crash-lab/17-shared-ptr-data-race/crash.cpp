// 09 - shared_ptr 一边被赋值，另一边被拷贝
//
// 崩溃诱因:两个线程同时访问同一个 std::shared_ptr 对象，一个写一个读。引用计数本身是原子的，
// 可 shared_ptr 对象里装着两个指针，两个指针的写入不是一个整体，读者可能读到"新的对象指针
// 配旧的控制块指针"这样的撕裂组合，引用计数于是被加到了错误的控制块上。
//
// 用法: ./crash race    两个线程直接读写同一个全局 shared_ptr(默认)
//       ./crash locked  读写都放进同一把 std::mutex
//       ./crash atomic  换成 std::atomic<std::shared_ptr<int>>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>

static std::shared_ptr<int> gsp = std::make_shared<int>(0);
static std::atomic<bool> stop{false};
static std::mutex g_mutex;

static void run_race() {
    std::printf("sizeof(std::shared_ptr<int>) = %zu bytes\n", sizeof(std::shared_ptr<int>));
    std::thread writer([] {
        for (long i = 1; !stop; ++i) {
            gsp = std::make_shared<int>(static_cast<int>(i)); // 写:两个指针先后被覆盖
        }
    });
    std::thread reader([] {
        long reads = 0;
        while (!stop) {
            std::shared_ptr<int> local = gsp; // 读:两个指针先后被拷走，再给控制块加一
            (void)*local;
            ++reads;
        }
        std::printf("reader made %ld copies\n", reads);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    stop = true;
    writer.join();
    reader.join();
    std::printf("survived, final use_count = %ld\n", static_cast<long>(gsp.use_count()));
}

static void run_locked() {
    std::thread writer([] {
        for (long i = 1; !stop; ++i) {
            auto fresh = std::make_shared<int>(static_cast<int>(i));
            std::lock_guard<std::mutex> lock(g_mutex);
            gsp = fresh;
        }
    });
    std::thread reader([] {
        long reads = 0;
        while (!stop) {
            std::shared_ptr<int> local;
            {
                std::lock_guard<std::mutex> lock(g_mutex);
                local = gsp;
            }
            (void)*local;
            ++reads;
        }
        std::printf("reader made %ld copies\n", reads);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    stop = true;
    writer.join();
    reader.join();
    std::printf("survived, final use_count = %ld\n", static_cast<long>(gsp.use_count()));
}

static void run_atomic() {
    std::atomic<std::shared_ptr<int>> asp{std::make_shared<int>(0)};
    std::thread writer([&asp] {
        for (long i = 1; !stop; ++i) {
            asp.store(std::make_shared<int>(static_cast<int>(i))); // 两个指针作为一个整体被替换
        }
    });
    std::thread reader([&asp] {
        long reads = 0;
        while (!stop) {
            std::shared_ptr<int> local = asp.load();
            (void)*local;
            ++reads;
        }
        std::printf("reader made %ld copies\n", reads);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    stop = true;
    writer.join();
    reader.join();
    std::printf("survived, final use_count = %ld\n", static_cast<long>(asp.load().use_count()));
}

int main(int argc, char** argv) {
    // 禁用 stdout 缓冲，崩溃前的输出才能看到
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const char* mode = argc > 1 ? argv[1] : "race";
    if (std::strcmp(mode, "locked") == 0) {
        run_locked();
    } else if (std::strcmp(mode, "atomic") == 0) {
        run_atomic();
    } else {
        run_race();
    }
    return 0;
}
