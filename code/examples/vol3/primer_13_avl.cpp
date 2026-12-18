// primer 13「旋转：把歪的树扶正」配套实验
// 实验一：三个节点的最小例子，看一次单旋和一次双旋前后前序、中序的变化
// 实验二：手写 AVL 树按顺序与倒序插入 1 到 1000，打印高度与旋转次数
// 编译：g++ -std=c++23 -O2 primer_13_avl.cpp -o primer_13_avl

#include <algorithm>
#include <cstdio>

// ---------- 实验一用的普通二叉搜索树，旋转手工做 ----------

struct PlainNode {
    int key;
    PlainNode* l;
    PlainNode* r;
    explicit PlainNode(int k) : key(k), l(nullptr), r(nullptr) {}
};

PlainNode* plainInsert(PlainNode* n, int key) {
    if (!n)
        return new PlainNode(key);
    if (key < n->key)
        n->l = plainInsert(n->l, key);
    else
        n->r = plainInsert(n->r, key);
    return n;
}

// 右旋：把 y 的左孩子 x 提上来，y 降下去当 x 的右孩子
PlainNode* rotRight(PlainNode* y) {
    PlainNode* x = y->l;
    y->l = x->r;
    x->r = y;
    return x;
}

// 左旋：把 x 的右孩子 y 提上来，x 降下去当 y 的左孩子
PlainNode* rotLeft(PlainNode* x) {
    PlainNode* y = x->r;
    x->r = y->l;
    y->l = x;
    return y;
}

void preOrder(PlainNode* n, bool& first) {
    if (!n)
        return;
    std::printf(first ? "%d" : " %d", n->key);
    first = false;
    preOrder(n->l, first);
    preOrder(n->r, first);
}

void inOrder(PlainNode* n, bool& first) {
    if (!n)
        return;
    inOrder(n->l, first);
    std::printf(first ? "%d" : " %d", n->key);
    first = false;
    inOrder(n->r, first);
}

void printBoth(const char* tag, PlainNode* root) {
    bool f = true;
    std::printf("%s 前序:", tag);
    preOrder(root, f);
    std::printf("\n%s 中序:", tag);
    f = true;
    inOrder(root, f);
    std::printf("\n");
}

// ---------- 实验二用的 AVL 树，节点多存一个高度 ----------

struct AvlNode {
    int key;
    int h; // 以这个节点为根的子树高度，空树算 0
    AvlNode* l;
    AvlNode* r;
    explicit AvlNode(int k) : key(k), h(1), l(nullptr), r(nullptr) {}
};

long long spins = 0;   // 单旋次数，一次双旋记两次
long long doubles = 0; // 双旋次数

int h(AvlNode* n) {
    return n ? n->h : 0;
}

void pull(AvlNode* n) {
    n->h = 1 + std::max(h(n->l), h(n->r));
}

AvlNode* avlRotRight(AvlNode* y) {
    AvlNode* x = y->l;
    y->l = x->r;
    x->r = y;
    pull(y);
    pull(x);
    ++spins;
    return x;
}

AvlNode* avlRotLeft(AvlNode* x) {
    AvlNode* y = x->r;
    x->r = y->l;
    y->l = x;
    pull(x);
    pull(y);
    ++spins;
    return y;
}

// 插入后沿途检查平衡因子，绝对值到 2 就转
AvlNode* rebalance(AvlNode* n) {
    pull(n);
    int bf = h(n->l) - h(n->r);
    if (bf > 1) {
        if (h(n->l->l) < h(n->l->r)) { // 左右型，先对孩子左旋
            n->l = avlRotLeft(n->l);
            ++doubles;
        }
        return avlRotRight(n);
    }
    if (bf < -1) {
        if (h(n->r->r) < h(n->r->l)) { // 右左型，先对孩子右旋
            n->r = avlRotRight(n->r);
            ++doubles;
        }
        return avlRotLeft(n);
    }
    return n;
}

AvlNode* avlInsert(AvlNode* n, int key) {
    if (!n)
        return new AvlNode(key);
    if (key < n->key)
        n->l = avlInsert(n->l, key);
    else
        n->r = avlInsert(n->r, key);
    return rebalance(n);
}

int main() {
    std::printf("== 实验一：三个节点的最小例子 ==\n");

    // 情形一：3、2、1，插在外侧（左左），一次右旋
    PlainNode* t1 = nullptr;
    for (int k : {3, 2, 1})
        t1 = plainInsert(t1, k);
    printBoth("右旋前", t1);
    t1 = rotRight(t1); // 3 是根，转它的左孩子 2 上来
    printBoth("右旋后", t1);

    // 情形二：3、1、2，插在内侧（左右），先对孩子左旋再对自己右旋
    PlainNode* t2 = nullptr;
    for (int k : {3, 1, 2})
        t2 = plainInsert(t2, k);
    printBoth("双旋前", t2);
    t2->l = rotLeft(t2->l); // 孩子转完才轮到自己
    t2 = rotRight(t2);      // 再轮到自己
    printBoth("双旋后", t2);

    std::printf("== 实验二：AVL 树把一千个节点压平 ==\n");

    AvlNode* a = nullptr;
    for (int k = 1; k <= 1000; ++k)
        a = avlInsert(a, k);
    std::printf("顺序插入 1..1000   高度=%d 旋转=%lld 其中双旋=%lld\n", h(a), spins, doubles);

    spins = 0;
    doubles = 0;
    AvlNode* b = nullptr;
    for (int k = 1000; k >= 1; --k)
        b = avlInsert(b, k);
    std::printf("倒序插入 1000..1   高度=%d 旋转=%lld 其中双旋=%lld\n", h(b), spins, doubles);
    return 0;
}
