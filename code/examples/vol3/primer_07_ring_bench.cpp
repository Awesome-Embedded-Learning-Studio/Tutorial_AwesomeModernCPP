// primer_07_ring_bench.cpp
// 同一件先进先出的活（入队 N 个再出队 N 个），vector
// 当队列、std::queue、手写环形缓冲区三个选手计时，各跑五遍

// 实验二：同一 workload（入队 N 个再出队 N 个，N = 100000），三种队列计时，各跑五遍
#include <chrono>
#include <cstdio>
#include <queue>
#include <vector>

constexpr int N = 100000;
constexpr int CAP = N + 1; // 牺牲一个格子，物理容量比装得下的多 1

long long now_us() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

struct Ring {
    int buf[CAP] = {};
    int head = 0, tail = 0;
    void push(int v) {
        buf[tail] = v;
        tail = (tail + 1) % CAP;
    }
    int pop() {
        int v = buf[head];
        head = (head + 1) % CAP;
        return v;
    }
};

long long run_vector() {
    std::vector<int> v;
    v.reserve(N);
    long long sink = 0;
    long long t0 = now_us();
    for (int i = 0; i < N; ++i)
        v.push_back(i);
    for (int i = 0; i < N; ++i) {
        sink += v.front();
        v.erase(v.begin());
    }
    long long t1 = now_us();
    if (sink == 42)
        std::puts("");
    return t1 - t0;
}

long long run_queue() {
    std::queue<int> q;
    long long sink = 0;
    long long t0 = now_us();
    for (int i = 0; i < N; ++i)
        q.push(i);
    for (int i = 0; i < N; ++i) {
        sink += q.front();
        q.pop();
    }
    long long t1 = now_us();
    if (sink == 42)
        std::puts("");
    return t1 - t0;
}

long long run_ring() {
    Ring r;
    long long sink = 0;
    long long t0 = now_us();
    for (int i = 0; i < N; ++i)
        r.push(i);
    for (int i = 0; i < N; ++i)
        sink += r.pop();
    long long t1 = now_us();
    if (sink == 42)
        std::puts("");
    return t1 - t0;
}

int main() {
    long long rv[5], rq[5], rr[5];
    for (int i = 0; i < 5; ++i) {
        rv[i] = run_vector();
        rq[i] = run_queue();
        rr[i] = run_ring();
    }
    auto median = [](long long* a) {
        for (int i = 1; i < 5; ++i) {
            long long k = a[i];
            int j = i - 1;
            while (j >= 0 && a[j] > k) {
                a[j + 1] = a[j];
                --j;
            }
            a[j + 1] = k;
        }
        return a[2];
    };
    std::puts("enqueue N + dequeue N, N = 100000, 5 runs each (microseconds):");
    std::printf("vector erase(begin()): runs = %lld %lld %lld %lld %lld, median = %lld\n", rv[0],
                rv[1], rv[2], rv[3], rv[4], median(rv));
    std::printf("std::queue<int>      : runs = %lld %lld %lld %lld %lld, median = %lld\n", rq[0],
                rq[1], rq[2], rq[3], rq[4], median(rq));
    std::printf("ring buffer          : runs = %lld %lld %lld %lld %lld, median = %lld\n", rr[0],
                rr[1], rr[2], rr[3], rr[4], median(rr));
    return 0;
}
