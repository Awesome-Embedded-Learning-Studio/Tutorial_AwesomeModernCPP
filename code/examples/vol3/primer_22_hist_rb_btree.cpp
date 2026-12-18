// 来历篇 22 的最小复现：同一批 key，先种成一棵红黑树，再把红链并回 2-3-4 树。
// 思路出自 Guibas 与 Sedgewick 1978 年论文里的染色条件与唯一解码定理，
// 程序只演示「同一个东西的两种画法」，不追求论文里的各种变体。
#include <cstddef>
#include <iostream>
#include <vector>

struct Node {
    int key = 0;
    bool red = true;
    Node* left = nullptr;
    Node* right = nullptr;
    Node* parent = nullptr;
};

Node* g_root = nullptr;

void rotate_left(Node*& root, Node* x) {
    Node* y = x->right;
    x->right = y->left;
    if (y->left)
        y->left->parent = x;
    y->parent = x->parent;
    if (!x->parent)
        root = y;
    else if (x->parent->left == x)
        x->parent->left = y;
    else
        x->parent->right = y;
    y->left = x;
    x->parent = y;
}

void rotate_right(Node*& root, Node* x) {
    Node* y = x->left;
    x->left = y->right;
    if (y->right)
        y->right->parent = x;
    y->parent = x->parent;
    if (!x->parent)
        root = y;
    else if (x->parent->left == x)
        x->parent->left = y;
    else
        x->parent->right = y;
    y->right = x;
    x->parent = y;
}

void insert_fixup(Node*& root, Node* z) {
    while (z->parent && z->parent->red) {
        Node* g = z->parent->parent;
        Node* u = (g->left == z->parent) ? g->right : g->left;
        if (u && u->red) {
            z->parent->red = false;
            u->red = false;
            g->red = true;
            z = g;
        } else {
            if (g->left == z->parent) {
                if (z == z->parent->right) {
                    z = z->parent;
                    rotate_left(root, z);
                }
                z->parent->red = false;
                g->red = true;
                rotate_right(root, g);
            } else {
                if (z == z->parent->left) {
                    z = z->parent;
                    rotate_right(root, z);
                }
                z->parent->red = false;
                g->red = true;
                rotate_left(root, g);
            }
        }
    }
    root->red = false;
}

void rb_insert(int key) {
    Node* z = new Node{key, true, nullptr, nullptr, nullptr};
    Node* y = nullptr;
    Node* x = g_root;
    while (x) {
        y = x;
        x = (key < x->key) ? x->left : x->right;
    }
    z->parent = y;
    if (!y)
        g_root = z;
    else if (key < y->key)
        y->left = z;
    else
        y->right = z;
    insert_fixup(g_root, z);
}

// 三条不变量逐项检查，返回问题数
int check(Node* n, int black_above, int& black_height, bool is_root) {
    if (!n) {
        if (black_height < 0)
            black_height = black_above;
        return (black_height == black_above) ? 0 : 1;
    }
    int bad = 0;
    if (is_root && n->red)
        bad += 1; // 根应当是黑的
    if (n->red && ((n->left && n->left->red) || (n->right && n->right->red)))
        bad += 1; // 红红不相邻
    int next = black_above + (n->red ? 0 : 1);
    bad += check(n->left, next, black_height, false);
    bad += check(n->right, next, black_height, false);
    return bad;
}

void print_levels(Node* n) {
    std::vector<Node*> cur{n};
    while (!cur.empty()) {
        std::vector<Node*> nxt;
        for (Node* p : cur) {
            std::cout << p->key << (p->red ? "r " : "b ");
            if (p->left)
                nxt.push_back(p->left);
            if (p->right)
                nxt.push_back(p->right);
        }
        std::cout << "\n";
        cur = nxt;
    }
}

struct BigNode { // 2-3-4 树的一个结点：一到三个 key
    std::vector<int> keys;
    std::vector<const Node*> kids; // kids.size() == keys.size() + 1
};

BigNode decode(Node* n) { // 把黑结点连上它的红孩子并成一个 2-3-4 结点
    BigNode out;
    out.keys.push_back(n->key);
    Node* cs[2] = {n->left, n->right};
    for (Node* c : cs) {
        if (!c)
            continue;
        if (!c->red) {
            out.kids.push_back(c);
            continue;
        }
        out.keys.push_back(c->key); // 红链把结点并进同一个 3-结点或 4-结点
        Node* rc[2] = {c->left, c->right};
        for (Node* d : rc)
            if (d)
                out.kids.push_back(d);
    }
    // key 排好，孩子跟着归位：红孩子只在同层并入，直接排序即可
    for (std::size_t i = 1; i < out.keys.size(); ++i) {
        int k = out.keys[i];
        std::size_t j = i;
        while (j > 0 && out.keys[j - 1] > k) {
            out.keys[j] = out.keys[j - 1];
            --j;
        }
        out.keys[j] = k;
    }
    return out;
}

void print_big(const Node* n) { // 按层打印 2-3-4 画法
    std::vector<const Node*> cur{n};
    while (!cur.empty()) {
        std::vector<const Node*> nxt;
        for (const Node* p : cur) {
            BigNode b = decode(const_cast<Node*>(p));
            std::cout << "[";
            for (std::size_t i = 0; i < b.keys.size(); ++i) {
                if (i)
                    std::cout << " ";
                std::cout << b.keys[i];
            }
            std::cout << "] ";
            for (const Node* k : b.kids)
                nxt.push_back(k);
        }
        std::cout << "\n";
        cur = nxt;
    }
}

int main() {
    for (int k = 1; k <= 10; ++k)
        rb_insert(k);

    std::cout << "== 红黑画法（r 红 b 黑，按层）==\n";
    print_levels(g_root);

    int bh = -1;
    int bad = check(g_root, 0, bh, true);
    std::cout << "不变量：根黑且红红不相邻且各空位黑节点数相同 = " << (bad == 0 ? "是" : "否")
              << "（黑高 " << bh << "）\n";

    std::cout << "== 2-3-4 画法（[] 里是一个结点的全部 key，按层）==\n";
    print_big(g_root);
    return 0;
}
