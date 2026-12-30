// 崩溃实验室 22 的修法
//
// 用 std::unique_ptr 持节点，链表头一析构整条链跟着析构。
// 或者直接用 std::forward_list，不用自己管。

#include <cstdio>
#include <forward_list>

int main() {
    std::forward_list<int> list;
    for (int i = 1; i <= 100; ++i)
        list.push_front(i);
    std::printf("allocated 100 nodes, front=%d\n", list.front());
    return 0; // list 析构时全部释放
}
