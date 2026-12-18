// primer 08 配套实验：deque 的分块
// 编译：g++ -std=c++23 -O2 primer_08_deque_blocks.cpp -o deque_blocks
// 用法：./deque_blocks [步长]
//   不带参数：实验一打印前 140 个元素的全部地址。
//   带步长 N：只打印下标 0, N, 2N, ... 的地址，另补 d[127] 与 d[128] 两行，文章里用 16。
// 本机 g++ 16.2.1（libstdc++）。地址与计时随机器变化，正文只讲趋势与倍数。
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <random>
#include <vector>

using Clock = std::chrono::steady_clock;

static double elapsed_us(Clock::time_point t0, Clock::time_point t1) {
    return std::chrono::duration<double, std::micro>(t1 - t0).count();
}

int main(int argc, char** argv) {
    int stride = 1;
    if (argc > 1)
        stride = std::max(1, std::atoi(argv[1]));

    std::cout << "== experiment 1: block layout of std::deque<int> ==\n";
    std::deque<int> d;
    for (int i = 0; i < 300; ++i)
        d.push_back(i);
    std::cout << "element addresses, stride " << stride << ", plus d[127] and d[128]:\n";
    for (int i = 0; i < 140; i += stride) {
        std::cout << "d[" << i << "] = " << static_cast<const void*>(&d[i]) << '\n';
    }
    std::cout << "d[127] = " << static_cast<const void*>(&d[127]) << '\n';
    std::cout << "d[128] = " << static_cast<const void*>(&d[128]) << '\n';
    std::cout << "sizeof(std::deque<int>) = " << sizeof(std::deque<int>) << '\n';
    std::cout << "sizeof(std::vector<int>) = " << sizeof(std::vector<int>) << '\n';

    std::cout << "\n== experiment 2: push at both ends, old addresses intact ==\n";
    std::deque<int> dq;
    for (int i = 0; i < 10; ++i)
        dq.push_back(i);
    const int* head = &dq[0];
    const int* mid = &dq[5];
    const int* tail = &dq[9];
    std::cout << "deque before: [0]=" << head << " [5]=" << mid << " [9]=" << tail << '\n';
    for (int i = 0; i < 100000; ++i)
        dq.push_back(i);
    for (int i = 0; i < 100000; ++i)
        dq.push_front(i);
    std::cout << "deque after : [0]=" << head << " [5]=" << mid << " [9]=" << tail << '\n';

    std::vector<int> v;
    for (int i = 0; i < 10; ++i)
        v.push_back(i);
    const int* vh = &v[0];
    std::cout << "vector before: [0]=" << vh << '\n';
    for (int i = 0; i < 100000; ++i)
        v.push_back(i);
    std::cout << "vector after : [0]=" << &v[0] << " (was " << vh << ")\n";

    std::cout << "\n== experiment 3: random access (shuffled indices), 100000 lookups, 5 runs "
                 "(microseconds) ==\n";
    constexpr int N = 100000;
    std::deque<int> da;
    std::vector<int> va;
    for (int i = 0; i < N; ++i) {
        da.push_back(i);
        va.push_back(i);
    }
    std::vector<int> idx(N);
    for (int i = 0; i < N; ++i)
        idx[i] = i;
    std::mt19937 rng(20261218);
    std::shuffle(idx.begin(), idx.end(), rng);
    double dr[5], vr[5], ds[5], vs[5];
    std::uint64_t sum = 0;
    for (int run = 0; run < 5; ++run) {
        auto t0 = Clock::now();
        for (int i = 0; i < N; ++i)
            sum += static_cast<std::uint64_t>(da[static_cast<std::size_t>(idx[i])]);
        auto t1 = Clock::now();
        dr[run] = elapsed_us(t0, t1);
        auto s0 = Clock::now();
        for (int i = 0; i < N; ++i)
            sum += static_cast<std::uint64_t>(va[static_cast<std::size_t>(idx[i])]);
        auto s1 = Clock::now();
        vr[run] = elapsed_us(s0, s1);
        ds[run] = dr[run];
        vs[run] = vr[run];
    }
    std::sort(ds, ds + 5);
    std::sort(vs, vs + 5);
    std::cout << "deque : runs =";
    for (int i = 0; i < 5; ++i)
        std::cout << ' ' << dr[i];
    std::cout << ", median = " << ds[2] << '\n';
    std::cout << "vector: runs =";
    for (int i = 0; i < 5; ++i)
        std::cout << ' ' << vr[i];
    std::cout << ", median = " << vs[2] << '\n';
    if (sum == 1)
        std::cout << "unreachable\n"; // 防止访问循环被整体优化掉
    return 0;
}
