// primer 25「通用哈希与哈希洪水」配套实验
// 实验一：在 p=1009、m=101 上穷举一次通用哈希族，数任意一对 x≠y 撞桶的比例
// 实验二：固定桶数的链式哈希表，弱哈希（按长度）对上好哈希（混合值），数比较次数
// 编译：g++ -std=c++23 -O2 primer_25_universal_hash.cpp -o primer_25_universal_hash

#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

static constexpr std::uint64_t P = 1009;
static constexpr std::uint64_t M = 101;

// 族 h_{a,b}(x) = ((a*x + b) mod p) mod m，a 从 1 到 p-1，b 从 0 到 p-1
int main() {
    std::printf("== 实验一：通用哈希族的同桶概率 ==\n");
    for (auto [x, y] : {std::pair<std::uint64_t, std::uint64_t>{1, 2}, {17, 901}, {0, 1008}}) {
        long long total = 0, hit = 0;
        for (std::uint64_t a = 1; a < P; ++a) {
            for (std::uint64_t b = 0; b < P; ++b) {
                ++total;
                auto h = [&](std::uint64_t v) { return ((a * v + b) % P) % M; };
                if (h(x) == h(y))
                    ++hit;
            }
        }
        std::printf("  x=%llu y=%llu 同桶 %lld/%lld = %.5f，1/m = %.5f\n",
                    static_cast<unsigned long long>(x), static_cast<unsigned long long>(y), hit,
                    total, static_cast<double>(hit) / total, 1.0 / static_cast<double>(M));
    }

    std::printf("\n== 实验二：弱哈希与好哈希的链式查找 ==\n");
    struct Entry {
        std::string key;
        Entry* next;
    };
    auto weak = [](const std::string& s) {
        return s.size(); // 只看长度，同长度的 key 全撞
    };
    auto good = [](const std::string& s) {
        std::uint64_t h = 1469598103934665603ULL;
        for (unsigned char c : s) {
            h ^= c;
            h *= 1099511628211ULL;
        }
        return static_cast<std::size_t>(h);
    };

    for (int n : {2000, 4000, 8000}) {
        std::vector<std::string> keys;
        keys.reserve(n);
        for (int i = 0; i < n; ++i) {
            char buf[16];
            std::snprintf(buf, sizeof buf, "%08d", i);
            keys.emplace_back(buf);
        }
        for (int pass = 0; pass < 2; ++pass) {
            constexpr std::size_t buckets = 4096;
            std::vector<std::vector<int>> table(buckets);
            long long compares = 0;
            for (int i = 0; i < n; ++i) {
                std::size_t h = pass == 0 ? weak(keys[i]) : good(keys[i]);
                std::size_t b = h % buckets;
                for (int idx : table[b]) {
                    ++compares;
                    (void)idx;
                }
                table[b].push_back(i);
            }
            std::printf("  n=%5d %s：比较 %lld 次\n", n,
                        pass == 0 ? "弱哈希(按长度)" : "好哈希(FNV-1a)", compares);
        }
    }
}
