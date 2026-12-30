// 09 - shared_ptr 数据竞争的修法
//
// 思路:同一个 shared_ptr 对象不能被两个线程同时碰。要么用锁把它整体护住，要么换成
// std::atomic<std::shared_ptr<T>>，让两个指针作为一个整体被替换。

#include <atomic>
#include <chrono>
#include <cstdio>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

// 修法一:一把互斥锁护住每一次读写
static void fix_mutex() {
    std::shared_ptr<int> sp = std::make_shared<int>(0);
    std::mutex m;
    std::atomic<bool> stop{false};
    std::thread writer([&] {
        for (long i = 1; !stop; ++i) {
            auto fresh = std::make_shared<int>(static_cast<int>(i));
            std::lock_guard<std::mutex> lock(m);
            sp = fresh;
        }
    });
    std::thread reader([&] {
        long reads = 0;
        while (!stop) {
            std::shared_ptr<int> local;
            {
                std::lock_guard<std::mutex> lock(m);
                local = sp;
            }
            (void)*local;
            ++reads;
        }
        std::printf("fix 1: reader made %ld copies\n", reads);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    stop = true;
    writer.join();
    reader.join();
}

// 修法二:C++20 的 std::atomic<std::shared_ptr<T>>，不用自己拿锁
static void fix_atomic() {
    std::atomic<std::shared_ptr<int>> asp{std::make_shared<int>(0)};
    std::atomic<bool> stop{false};
    std::thread writer([&] {
        for (long i = 1; !stop; ++i)
            asp.store(std::make_shared<int>(static_cast<int>(i)));
    });
    std::thread reader([&] {
        long reads = 0;
        while (!stop) {
            std::shared_ptr<int> local = asp.load();
            (void)*local;
            ++reads;
        }
        std::printf("fix 2: reader made %ld copies\n", reads);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    stop = true;
    writer.join();
    reader.join();
}

// 修法三:根本不共享可变的 shared_ptr。生产者把指针交出去之后再也不碰它，
// 交给消费者的是一份独立的副本，两边各改各的对象。
static void fix_hand_off() {
    std::vector<std::shared_ptr<int>> produced;
    for (int i = 0; i < 4; ++i)
        produced.push_back(std::make_shared<int>(i));
    std::atomic<bool> stop{false};
    std::thread consumer([&] {
        long reads = 0;
        while (!stop) {
            for (const auto& p : produced) { // 只读生产者给的那一份，不再有谁去改它
                (void)*p;
                ++reads;
            }
        }
        std::printf("fix 3: consumer read %ld times\n", reads);
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    stop = true;
    consumer.join();
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    fix_mutex();
    fix_atomic();
    fix_hand_off();
    std::printf("nothing torn, exit code will be 0\n");
    return 0;
}
