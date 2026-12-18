// primer_03_erase_after.cpp
// 单链表删除演示：串起 10、20、30，用 erase_after 拿掉 20，再传空指针确认判空生效

#include <cstdio>

struct Node {
    int val;
    Node* next;
};

void erase_after(Node* prev) {
    if (prev == nullptr || prev->next == nullptr) {
        return; // 空链，或者 prev 已经是最后一个节点，没有可删的
    }
    Node* victim = prev->next;
    prev->next = victim->next; // 前一家把纸条改写给下一家
    delete victim;
}

int main() {
    Node* c = new Node{30, nullptr};
    Node* b = new Node{20, c};
    Node* a = new Node{10, b};
    Node* head = a;

    erase_after(a); // 拿掉 20：a 的纸条从指向 b 改成指向 c
    for (Node* p = head; p != nullptr; p = p->next) {
        std::printf("%d\n", p->val);
    }

    erase_after(nullptr); // 判空：传进去空指针，什么也不发生
    for (Node* p = head; p != nullptr; p = p->next) {
        std::printf("%d\n", p->val);
    }

    while (head != nullptr) { // 逐个释放剩下的节点，防止泄漏
        Node* dead = head;
        head = head->next;
        delete dead;
    }
}
