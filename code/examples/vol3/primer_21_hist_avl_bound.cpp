// 来历篇 21 的最小复现：照 AVL 论文与 Knuth Theorem A 的说法核树高的界。
// 顺序插入 1..N，打印实际高度与两条界：lg(N+1) 与 1.4404*lg(N+2)-0.3277。
#include <algorithm>
#include <cmath>
#include <cstdio>

struct Node {
    int key;
    Node* l = nullptr;
    Node* r = nullptr;
    int h = 1;
};

static int h(const Node* n) {
    return n ? n->h : 0;
}

static void pull(Node* n) {
    n->h = 1 + std::max(h(n->l), h(n->r));
}

static Node* rotRight(Node* y) {
    Node* x = y->l;
    y->l = x->r;
    x->r = y;
    pull(y);
    pull(x);
    return x;
}

static Node* rotLeft(Node* x) {
    Node* y = x->r;
    x->r = y->l;
    y->l = x;
    pull(x);
    pull(y);
    return y;
}

static Node* rebalance(Node* n) {
    pull(n);
    int bf = h(n->l) - h(n->r);
    if (bf > 1) {
        if (h(n->l->l) < h(n->l->r))
            n->l = rotLeft(n->l);
        return rotRight(n);
    }
    if (bf < -1) {
        if (h(n->r->r) < h(n->r->l))
            n->r = rotRight(n->r);
        return rotLeft(n);
    }
    return n;
}

static Node* insert(Node* n, int key) {
    if (n == nullptr)
        return new Node{key};
    if (key < n->key)
        n->l = insert(n->l, key);
    else
        n->r = insert(n->r, key);
    return rebalance(n);
}

int main() {
    for (int n : {10, 100, 1000}) {
        Node* root = nullptr;
        for (int i = 1; i <= n; ++i)
            root = insert(root, i);
        double lo = std::log2(static_cast<double>(n) + 1);
        double hi = 1.4404 * std::log2(static_cast<double>(n) + 2) - 0.3277;
        std::printf("N=%-5d height=%-3d lg(N+1)=%.2f  upper=%.2f\n", n, h(root), lo, hi);
    }
    return 0;
}
