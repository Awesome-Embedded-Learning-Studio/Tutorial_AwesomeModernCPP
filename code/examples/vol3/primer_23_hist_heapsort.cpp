// primer_23_hist_heapsort.cpp
// 复现 1964 年两篇算法通讯里各一份建堆法，同一个输入，各数一遍比较次数。
//   Williams, Algorithm 232: Heapsort —— 最小堆，从空堆起逐个插入（INHEAP，从底到顶），
//     原文记法：元素存进数组 A 的第 1 到 n 个格子里，父亲是 j÷2，A[1] 恒是最小元。
//   Floyd, Algorithm 245: Treesort 3 —— 从 n÷2 到 2 逐个往前把值朝叶子方向挪（原文叫 siftup），
//     原文注记：M[j÷2] ≥ M[j]（父亲不小于孩子，最大堆），随后逐轮取根与末尾交换，就地排成升序。
// 下标一律从 1 数起，跟两篇原文的记法一致，与今天 C++ 的 0 起始差一个平移。
#include <cstdio>
#include <utility>
#include <vector>

namespace {

long long g_williams_comparisons = 0;

// Williams 的 INHEAP：新元素放在末尾，比父亲小就换上去，最小堆。
void inheap(std::vector<int>& A, int j) {
    while (j > 1) {
        const int father = j / 2; // 原文记法：父亲是 j÷2
        ++g_williams_comparisons;
        if (A[j] < A[father]) {
            std::swap(A[j], A[father]);
            j = father;
        } else {
            break;
        }
    }
}

long long g_floyd_build_comparisons = 0;
long long g_floyd_sort_comparisons = 0;

// Floyd 的 siftup：从 i 往叶子方向挪值（名字叫 siftup，方向朝下），最大堆。
void siftup_floyd(std::vector<int>& M, int i, int n, long long& counter) {
    while (true) {
        const int l = 2 * i;
        const int r = 2 * i + 1;
        if (l > n)
            break;
        int big = l;
        if (r <= n) {
            ++counter;
            if (M[l] < M[r])
                big = r;
        }
        ++counter;
        if (M[i] < M[big]) {
            std::swap(M[i], M[big]);
            i = big;
        } else {
            break;
        }
    }
}

} // namespace

int main() {
    const int n = 100000;
    std::vector<int> input;
    input.reserve(n);
    for (int x = 1; x <= n; ++x)
        input.push_back(x);

    // Williams：从空堆起，逐个插入建最小堆。
    std::vector<int> A;
    A.push_back(0); // 下标 0 空着不用
    for (const int x : input) {
        A.push_back(x);
        inheap(A, static_cast<int>(A.size()) - 1);
    }

    // Floyd：从 n÷2 起逐个往前建最大堆，再逐轮取根与末尾交换，就地排升序。
    std::vector<int> M;
    M.push_back(0); // 下标 0 空着不用
    for (const int x : input)
        M.push_back(x);
    for (int i = n / 2; i >= 2; --i)
        siftup_floyd(M, i, n, g_floyd_build_comparisons);
    for (int i = n; i >= 2; --i) {
        siftup_floyd(M, 1, i, g_floyd_sort_comparisons);
        std::swap(M[1], M[i]);
    }

    bool ascending = true;
    for (int i = 1; i < n; ++i) {
        if (M[i] > M[i + 1]) {
            ascending = false;
            break;
        }
    }

    std::printf("n = %d, input 1..%d ascending\n", n, n);
    std::printf("Williams (Alg. 232) insert one by one, min-heap : %lld comparisons\n",
                g_williams_comparisons);
    std::printf("  A[1], the least element = %d\n", A[1]);
    std::printf("Floyd (Alg. 245) from n/2 down to 2, max-heap    : %lld comparisons\n",
                g_floyd_build_comparisons);
    std::printf("  M[1] after build = %d\n", M[1]);
    std::printf(
        "  (Floyd's build loop stops at i = 2, the root is repaired at the first sort step)\n");
    std::printf("Floyd sort phase: %lld comparisons, ascending order: %s\n",
                g_floyd_sort_comparisons, ascending ? "yes" : "no");
    std::printf("  M[n] after sort = %d\n", M[n]);
    return 0;
}
