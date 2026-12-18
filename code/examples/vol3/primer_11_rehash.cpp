// primer 11 实验程序：装填因子与 rehash
// 实验一：装填因子怎么涨、什么时候换桶
// 实验二：逐个插入计时，看见贵的那些次
// 实验三：reserve 免掉 rehash（五遍取中位数）+ rehash 前后元素地址不变
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <unordered_map>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

long long nanos_between(Clock::time_point a, Clock::time_point b) {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(b - a).count();
}

long long median(std::vector<long long> v) {
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

// 返回总耗时（纳秒），插入过程中把每次插入的耗时记进 per_insert
long long timed_fill(std::unordered_map<int, int>& m, bool do_reserve,
                     std::vector<long long>* per_insert) {
    constexpr int kN = 100000;
    if (do_reserve) {
        m.reserve(kN);
    }
    auto t0 = Clock::now();
    for (int i = 0; i < kN; ++i) {
        auto ti = Clock::now();
        m.emplace(i, i);
        auto t1 = Clock::now();
        if (per_insert != nullptr) {
            per_insert->push_back(nanos_between(ti, t1));
        }
    }
    auto t1 = Clock::now();
    return nanos_between(t0, t1);
}

} // namespace

int main() {
    // 实验一：装填因子逼近上限、换桶之后掉回去。
    // 只打印装填因子第一次超过 0.8 之后到下一次换桶之间的行。
    std::printf("=== exp1: load factor growth, insert 70 elements ===\n");
    std::printf("%6s %12s %11s %15s\n", "size", "bucket_count", "load_factor", "max_load_factor");
    std::unordered_map<int, int> m1;
    std::size_t prev_buckets = m1.bucket_count();
    bool in_window = false;
    for (int i = 0; i < 70; ++i) {
        m1.emplace(i, i);
        double lf = m1.load_factor();
        bool buckets_changed = m1.bucket_count() != prev_buckets;
        if (lf > 0.8) {
            in_window = true;
        }
        if (in_window) {
            std::printf("%6d %12zu %11.3f %15.1f%s\n", static_cast<int>(m1.size()),
                        m1.bucket_count(), lf, m1.max_load_factor(),
                        buckets_changed ? "  <- rehash" : "");
        }
        if (buckets_changed) {
            prev_buckets = m1.bucket_count();
            in_window = false;
        }
    }

    // 实验二：逐个插入计时。开头先量计时器自身的开销：背靠背读两次时钟十万次，
    // 它的中位数就是每次插入计时都要付的底。之后打印插入的中位数、最大值、
    // 超过插入中位数一百倍的次数、发生时表里有多少元素。
    std::printf("\n=== exp2: per-insert timing, insert 100000 elements ===\n");
    {
        std::vector<long long> clock_overhead;
        clock_overhead.reserve(100000);
        for (int i = 0; i < 100000; ++i) {
            auto c0 = Clock::now();
            auto c1 = Clock::now();
            clock_overhead.push_back(nanos_between(c0, c1));
        }
        std::printf("clock pair overhead median: %lld ns\n", median(clock_overhead));
        std::unordered_map<int, int> m2;
        std::vector<long long> per_insert;
        per_insert.reserve(100000);
        long long total = timed_fill(m2, false, &per_insert);
        long long med = median(per_insert);
        long long mx = *std::max_element(per_insert.begin(), per_insert.end());
        long long threshold = med * 100;
        std::vector<int> expensive_sizes;
        for (std::size_t i = 0; i < per_insert.size(); ++i) {
            if (per_insert[i] > threshold) {
                expensive_sizes.push_back(static_cast<int>(i) + 1);
            }
        }
        std::printf("median insert  : %lld ns\n", med);
        std::printf("max insert     : %lld ns\n", mx);
        std::printf("total          : %lld ns\n", total);
        std::printf("inserts > 100x median: %zu\n", expensive_sizes.size());
        std::printf("sizes at those inserts:");
        for (int s : expensive_sizes) {
            std::printf(" %d", s);
        }
        std::printf("\n");
        std::printf("final bucket_count: %zu\n", m2.bucket_count());
    }

    // 实验三：reserve 与不 reserve，各跑五遍，取中位数。
    std::printf("\n=== exp3: reserve vs no reserve, 5 runs each ===\n");
    {
        std::vector<long long> with_r;
        std::vector<long long> without_r;
        for (int run = 0; run < 5; ++run) {
            std::unordered_map<int, int> a;
            with_r.push_back(timed_fill(a, true, nullptr));
            std::unordered_map<int, int> b;
            without_r.push_back(timed_fill(b, false, nullptr));
        }
        std::printf("with reserve    median: %lld ns\n", median(with_r));
        std::printf("without reserve median: %lld ns\n", median(without_r));
    }

    // 实验三后半：rehash 前后，同一个元素的地址不变。
    std::printf("\n=== exp3b: address of one element across a rehash ===\n");
    {
        std::unordered_map<int, int> m3;
        for (int i = 0; i < 10; ++i) {
            m3.emplace(i, i * 10);
        }
        auto it_before = m3.find(7);
        const int* addr_before = &it_before->second;
        std::size_t buckets_before = m3.bucket_count();
        std::printf("before rehash: key=7 value=%d buckets=%zu address=%p\n", it_before->second,
                    buckets_before, static_cast<const void*>(addr_before));
        m3.rehash(4096);
        auto it_after = m3.find(7);
        const int* addr_after = &it_after->second;
        std::printf("after  rehash: key=7 value=%d buckets=%zu address=%p\n", it_after->second,
                    m3.bucket_count(), static_cast<const void*>(addr_after));
        std::printf("same address: %s\n", addr_before == addr_after ? "yes" : "no");
    }
    return 0;
}
