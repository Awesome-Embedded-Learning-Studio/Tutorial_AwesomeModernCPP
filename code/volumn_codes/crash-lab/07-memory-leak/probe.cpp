// 崩溃实验室 22 的对照:Direct leak 和 Indirect leak 怎么分
//
// ./probe head   全局头指针置空：整条链不可达，Direct 1 个（头）+ Indirect 99 个
// ./probe mid    从链上摘掉一个中间节点：只有它不可达，Direct 1 个，Indirect 0 个
// ./probe tail   摘掉尾巴：Direct 1 个，Indirect 0 个
// ./probe none   什么都不摘：没泄漏
//
// LSan 只报「从任何全局、静态或栈变量都走不到」的内存。头指针是全局的，
// 所以从它走得到的节点都不算丢。不可达的节点如果还指着别的节点，被指的那个算 Indirect。

#include <cstdio>
#include <cstring>

struct Node {
    int v;
    Node* next;
};

Node* g_head = nullptr; // 全局，函数返回后还活着

int main(int argc, char** argv) {
    const char* mode = argc > 1 ? argv[1] : "none";
    for (int i = 1; i <= 100; ++i)
        g_head = new Node{i, g_head};
    if (std::strcmp(mode, "head") == 0) {
        g_head = nullptr; // 头丢了，整条链都不可达
    } else if (std::strcmp(mode, "mid") == 0) {
        Node* p = g_head;
        for (int i = 0; i < 49; ++i)
            p = p->next;
        p->next = p->next->next; // 第 50 个节点从链上摘掉，没人指着它
    } else if (std::strcmp(mode, "tail") == 0) {
        Node* p = g_head;
        while (p->next->next)
            p = p->next;
        p->next = nullptr; // 尾巴摘掉
    }
    std::printf("%s: done, g_head->v=%d\n", mode, g_head ? g_head->v : -1);
    return 0;
}
