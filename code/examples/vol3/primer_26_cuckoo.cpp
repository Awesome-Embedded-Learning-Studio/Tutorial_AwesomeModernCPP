// primer 26「cuckoo hashing」配套实验
// 实验一：两张小表的踢人过程，一次插入可能把占位的人踢到它的备用位置
// 实验二：反复装到失败，看平均位移、最大位移和重来次数
// 编译：g++ -std=c++23 -O2 primer_26_cuckoo.cpp -o primer_26_cuckoo

#include <cstdint>
#include <cstdio>
#include <random>
#include <vector>

struct Cuckoo {
    std::vector<int> t1, t2;
    std::uint64_t seed1, seed2;
    long long moves = 0;

    Cuckoo(int m, std::uint64_t s1, std::uint64_t s2)
        : t1(m, -1), t2(m, -1), seed1(s1), seed2(s2) {}

    static std::uint64_t mix(std::uint64_t x) {
        x += 0x9e3779b97f4a7c15ULL;
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
        return x ^ (x >> 31);
    }
    int h1(int k) const {
        return static_cast<int>(mix(static_cast<std::uint64_t>(k) + seed1) % t1.size());
    }
    int h2(int k) const {
        return static_cast<int>(mix(static_cast<std::uint64_t>(k) + seed2) % t2.size());
    }

    bool insert(int k, int max_steps) {
        int cur = k;
        for (int step = 0; step < max_steps; ++step) {
            int p1 = h1(cur), p2 = h2(cur);
            if (t1[p1] == -1) {
                t1[p1] = cur;
                return true;
            }
            if (t2[p2] == -1) {
                t2[p2] = cur;
                return true;
            }
            // 两边都占了，跟表一的人换位置，把被踢的继续安置
            std::swap(t1[p1], cur);
            ++moves;
            // 被踢的人只能去它自己的另一张表
            int q2 = h2(cur);
            if (t2[q2] == -1) {
                t2[q2] = cur;
                return true;
            }
            std::swap(t2[q2], cur);
            ++moves;
        }
        return false; // 兜了一圈没放下，普通实现这时换哈希函数重来
    }
};

int main() {
    {
        std::printf("== 实验一：一次插入的踢人链 ==\n");
        Cuckoo c(4, 5, 32);
        for (int k : {1, 2, 3, 4, 5}) {
            long long before = c.moves;
            bool ok = c.insert(k, 32);
            std::printf("插入 %d：%s，位移 %lld 次\n", k, ok ? "放下" : "失败", c.moves - before);
        }
        std::printf("表一：");
        for (int x : c.t1)
            std::printf(" %2d", x);
        std::printf("\n表二：");
        for (int x : c.t2)
            std::printf(" %2d", x);
        std::printf("\n");
    }

    std::printf("\n== 实验二：装着装着就踢回原形 ==\n");
    std::mt19937 rng(7);
    for (int attempt = 0; attempt < 5; ++attempt) {
        const int m = 512;
        Cuckoo c(m, rng(), rng());
        int inserted = 0;
        for (int k = 0; k < 2 * m; ++k) {
            if (!c.insert(k, 64))
                break;
            ++inserted;
        }
        std::printf("  表长 %d+%d，装入 %d 个（负载 %.3f），平均位移 %.2f，总位移 %lld\n", m, m,
                    inserted, static_cast<double>(inserted) / (2 * m),
                    inserted ? static_cast<double>(c.moves) / inserted : 0.0, c.moves);
    }
}
