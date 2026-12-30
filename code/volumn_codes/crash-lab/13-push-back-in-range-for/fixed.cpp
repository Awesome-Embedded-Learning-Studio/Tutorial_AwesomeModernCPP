// 07 - 范围 for 循环里 push_back 的修法
//
// 思路:范围 for 循环体里不改容器。要追加的元素先记在别处,循环结束再一起放进去;
// 或者改成每轮重新读 size() 的下标循环,并且把"新加的元素这一轮要不要访问"想清楚。

#include <cstdio>
#include <vector>

// 修法一:先收集,循环结束再追加
static void fix_collect_first() {
    std::vector<int> v{1, 2, 3};
    std::vector<int> to_append;
    for (auto x : v) {
        if (x == 1)
            to_append.push_back(4);
    }
    v.insert(v.end(), to_append.begin(), to_append.end());
    std::printf("fix 1: size=%zu, elements are", v.size());
    for (int e : v)
        std::printf(" %d", e);
    std::printf("\n");
}

// 修法二:按下标遍历,每轮重新读 size(),想访问新加的元素就让它自然发生
static void fix_index_loop() {
    std::vector<int> v{1, 2, 3};
    for (std::size_t i = 0; i < v.size(); ++i) {
        if (v[i] == 1)
            v.push_back(4);
    }
    std::printf("fix 2: size=%zu, elements are", v.size());
    for (int e : v)
        std::printf(" %d", e);
    std::printf("\n");
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    fix_collect_first();
    fix_index_loop();
    std::printf("every element visited exactly as intended\n");
    return 0;
}
