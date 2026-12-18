// 堆：数组里的完全二叉树 —— 本篇三个实验合在一个程序里
// 实验一：数组就是树；实验二：上浮与下沉；实验三：建堆是线性的
// 本机 g++ 16.2.1，-std=c++23 -O2
#include <algorithm>
#include <cstdio>
#include <functional>
#include <string>
#include <utility>
#include <vector>

// 带计数的比较器：统计一次建堆或逐个插入到底比了多少次
struct CountLess {
    long long n = 0;
    bool operator()(int a, int b) {
        ++n;
        return a < b;
    }
};

void print_vec(const char* label, const std::vector<int>& v) {
    std::printf("%s", label);
    for (int x : v)
        std::printf(" %d", x);
    std::printf("\n");
}

// 逐个检查父亲不小于两个孩子，返回是否全部通过
bool check_heap_property(const std::vector<int>& v) {
    for (std::size_t i = 0; i < v.size(); ++i) {
        std::size_t l = 2 * i + 1, r = 2 * i + 2;
        if (l < v.size() && v[i] < v[l])
            return false;
        if (r < v.size() && v[i] < v[r])
            return false;
    }
    return true;
}

// 按层打印成树的样子，标注每个节点的下标
void print_tree(const std::vector<int>& v) {
    std::size_t level = 0, start = 0;
    while (start < v.size()) {
        std::size_t width = static_cast<std::size_t>(1) << level;
        std::printf("  层 %llu：", static_cast<unsigned long long>(level));
        for (std::size_t i = start; i < start + width && i < v.size(); ++i)
            std::printf("[%llu]%d ", static_cast<unsigned long long>(i), v[i]);
        std::printf("\n");
        start += width;
        ++level;
    }
}

// 上浮：新元素在下标 i，比父亲大就换上去
void sift_up(std::vector<int>& v, std::size_t i) {
    while (i > 0) {
        std::size_t p = (i - 1) / 2;
        if (v[p] < v[i]) {
            std::printf("  %d(下标%llu) 比父亲 %d(下标%llu) 大，换上去\n", v[i],
                        static_cast<unsigned long long>(i), v[p],
                        static_cast<unsigned long long>(p));
            std::swap(v[i], v[p]);
            i = p;
        } else {
            break;
        }
    }
}

// 下沉：根上的元素比较大的孩子小就换下去
void sift_down(std::vector<int>& v, std::size_t i) {
    const std::size_t n = v.size();
    while (true) {
        std::size_t l = 2 * i + 1, r = 2 * i + 2;
        if (l >= n)
            break;
        std::size_t big = l;
        if (r < n && v[l] < v[r])
            big = r;
        if (v[i] < v[big]) {
            std::printf("  %d(下标%llu) 比较大的孩子 %d(下标%llu) 小，换下去\n", v[i],
                        static_cast<unsigned long long>(i), v[big],
                        static_cast<unsigned long long>(big));
            std::swap(v[i], v[big]);
            i = big;
        } else {
            break;
        }
    }
}

int main() {
    std::printf("== 实验一：数组就是树 ==\n");
    std::vector<int> v{3, 1, 4, 1, 5, 9, 2, 6};
    print_vec("建堆前:", v);
    std::make_heap(v.begin(), v.end());
    print_vec("建堆后:", v);
    print_tree(v);
    std::printf("父亲不小于孩子：%s\n", check_heap_property(v) ? "全部通过" : "有违反");
    for (std::size_t i = 0; i < v.size(); ++i) {
        std::size_t l = 2 * i + 1, r = 2 * i + 2;
        std::size_t p = i > 0 ? (i - 1) / 2 : 0;
        std::printf(
            "  下标%llu：父亲%s（下标%llu） 左孩子%s（下标%llu） 右孩子%s（下标%llu）\n",
            static_cast<unsigned long long>(i),
            i == 0 ? "无，自己是根" : std::to_string(v[p]).c_str(),
            i == 0 ? 0ULL : static_cast<unsigned long long>(p),
            l < v.size() ? std::to_string(v[l]).c_str() : "无", static_cast<unsigned long long>(l),
            r < v.size() ? std::to_string(v[r]).c_str() : "无", static_cast<unsigned long long>(r));
    }

    std::printf("\n== 实验二：上浮和下沉 ==\n");
    std::printf("插入 10，放进末尾下标 8，开始上浮\n");
    v.push_back(10);
    sift_up(v, v.size() - 1);
    print_vec("上浮完:", v);
    std::printf("出堆：根拿走，末尾的 %d 放到根上，开始下沉\n", v.back());
    std::swap(v.front(), v.back());
    int taken = v.back();
    v.pop_back();
    std::printf("  取走的是根上原来的 10\n");
    sift_down(v, 0);
    print_vec("下沉完:", v);
    std::printf("刚才出堆拿到的元素是 %d\n", taken);

    std::printf("\n== 实验三：建堆是线性的 ==\n");
    for (int mode = 0; mode < 2; ++mode) {
        const char* name = mode == 0 ? "升序 1..100000" : "降序 100000..1";
        std::vector<int> base(100000);
        for (int i = 0; i < 100000; ++i)
            base[i] = mode == 0 ? i + 1 : 100000 - i;
        CountLess c1;
        std::vector<int> a = base;
        std::make_heap(a.begin(), a.end(), std::ref(c1));
        CountLess c2;
        std::vector<int> b;
        for (int x : base) {
            b.push_back(x);
            std::push_heap(b.begin(), b.end(), std::ref(c2));
        }
        std::printf("%s：make_heap 比较 %lld 次，逐个 push_heap 比较 %lld 次\n", name, c1.n, c2.n);
    }
    return 0;
}
