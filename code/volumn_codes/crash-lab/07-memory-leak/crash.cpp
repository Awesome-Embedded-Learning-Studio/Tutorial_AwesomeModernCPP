// 崩溃实验室 22 - new 出来的内存没人释放
//
// 100 个 Node 用链表串起来，函数返回时没人 delete。退出码 0，程序「正常」结束。
// g++ -fsanitize=address 一开就报：Direct leak 1 个（链表头）+ Indirect leak 99
// 个（头指着的其余节点）。clang++ 的 ASan 在本机不报，两家运行时不一样。 退出码 1。

#include <cstdio>

struct Node {
    int v;
    Node* next;
};

int main() {
    Node* head = nullptr;
    for (int i = 1; i <= 100; ++i)
        head = new Node{i, head};
    std::printf("allocated 100 nodes, head->v=%d\n", head->v);
    return 0; // 没人 delete
}
