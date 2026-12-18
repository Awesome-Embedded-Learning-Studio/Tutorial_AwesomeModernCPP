// primer 29「建堆为什么是线性的」配套实验
// 对若干规模，按 Floyd 的下沉法建最大堆，数比较次数，除以 n 看是不是常数
// 编译：g++ -std=c++23 -O2 primer_29_heapify_linear.cpp -o primer_29_heapify_linear

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

static long long comparisons = 0;

static void sift_down(std::vector<int>& v, std::size_t i, std::size_t n) {
    for (;;) {
        std::size_t l = 2 * i + 1, r = 2 * i + 2;
        if (l >= n)
            return;
        std::size_t big = l;
        if (r < n) {
            ++comparisons;
            if (v[r] > v[l])
                big = r;
        }
        ++comparisons;
        if (v[i] >= v[big])
            return;
        std::swap(v[i], v[big]);
        i = big;
    }
}

int main() {
    std::mt19937 rng(20261218);
    for (int n : {1000, 10000, 100000, 1000000, 10000000}) {
        std::vector<int> v(static_cast<std::size_t>(n));
        for (int& x : v)
            x = static_cast<int>(rng());
        comparisons = 0;
        for (std::size_t i = v.size() / 2; i-- > 0;)
            sift_down(v, i, v.size());
        double ratio = static_cast<double>(comparisons) / n;
        std::printf("N=%8d 比较 %10lld 次，比较/N = %.2f，log2(N)=%.1f\n", n, comparisons, ratio,
                    std::log2(static_cast<double>(n)));
    }
}
