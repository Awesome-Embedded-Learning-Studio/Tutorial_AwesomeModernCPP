// 红黑树：两个实验
//   实验一：按顺序插入 1 到 7，每插一个按层打印（红标 r、黑标 b），打印这一步做了什么
//   实验二：按顺序与倒序插入 1 到 1000，打印树高、旋转、变色、单次插入旋转最大值，并验证三条不变量
// 编译：g++ -std=c++23 -O2
#include <algorithm>
#include <cmath>
#include <cstdio>

enum Color { RED, BLACK };

struct Node {
    int key;
    Color color;
    Node* left = nullptr;
    Node* right = nullptr;
    Node* parent = nullptr;
    // 新节点一律涂红：涂黑必违第五条性质，涂红只可能违第四条
    Node(int k, Node* p) : key(k), color(RED), parent(p) {}
};

Node* root = nullptr;
long long rotations = 0;       // 总旋转次数
long long recolors = 0;        // 变色案次数（叔叔是红的修复轮）
long long rotThisInsert = 0;   // 当前这次插入转了几次
long long maxRotPerInsert = 0; // 单次插入旋转次数的最大值

// 左旋：x 降下去，它的右孩子 y 提上来，与上一篇 AVL 的左旋同一套动作
void rotate_left(Node*& root, Node* x) {
    Node* y = x->right;
    x->right = y->left;
    if (y->left)
        y->left->parent = x;
    y->parent = x->parent;
    if (!x->parent)
        root = y;
    else if (x == x->parent->left)
        x->parent->left = y;
    else
        x->parent->right = y;
    y->left = x;
    x->parent = y;
    ++rotations;
    ++rotThisInsert;
}

// 右旋：镜像
void rotate_right(Node*& root, Node* x) {
    Node* y = x->left;
    x->left = y->right;
    if (y->right)
        y->right->parent = x;
    y->parent = x->parent;
    if (!x->parent)
        root = y;
    else if (x == x->parent->right)
        x->parent->right = y;
    else
        x->parent->left = y;
    y->right = x;
    x->parent = y;
    ++rotations;
    ++rotThisInsert;
}

// 插入后的修复：父亲也是红的才需要动手，看叔叔的脸色行事
void fix_after_insert(Node*& root, Node* z) {
    while (z->parent && z->parent->color == RED) {
        Node* g = z->parent->parent;                           // 爷爷一定在：红父亲意味着爷爷存在
        Node* u = (g->left == z->parent) ? g->right : g->left; // 叔叔
        if (u && u->color == RED) {
            // 叔叔是红的：变色案，父、叔涂黑，爷爷涂红，问题往上推两层
            z->parent->color = BLACK;
            u->color = BLACK;
            g->color = RED;
            ++recolors;
            z = g;
        } else {
            // 叔叔是黑的（空指针同样算黑）：旋转案，转法同 AVL 的单旋双旋
            if (g->left == z->parent) {
                if (z == z->parent->right) {
                    z = z->parent;
                    rotate_left(root, z);
                } // 左右型，对孩子左旋
                z->parent->color = BLACK;
                g->color = RED;
                rotate_right(root, g); // 对爷爷右旋
            } else {
                if (z == z->parent->left) {
                    z = z->parent;
                    rotate_right(root, z);
                } // 右左型，对孩子右旋
                z->parent->color = BLACK;
                g->color = RED;
                rotate_left(root, g); // 对爷爷左旋
            }
        }
    }
    root->color = BLACK; // 收尾：根补回黑色
}

void insert(int k) {
    Node** cur = &root;
    Node* par = nullptr;
    while (*cur) {
        par = *cur;
        cur = (k < par->key) ? &par->left : &par->right;
    }
    Node* z = new Node(k, par);
    *cur = z;
    rotThisInsert = 0;
    fix_after_insert(root, z);
    if (rotThisInsert > maxRotPerInsert)
        maxRotPerInsert = rotThisInsert;
}

int height(Node* n) {
    return n ? 1 + std::max(height(n->left), height(n->right)) : 0;
}

// 按层打印：每层一行，红的标 r、黑的标 b
void print_levels(Node* n) {
    Node* queue[512];
    int head = 0, tail = 0;
    queue[tail++] = n;
    while (head < tail) {
        int levelEnd = tail; // 本层到 levelEnd 为止，后面是刚排进队的下一层
        for (int i = head; i < levelEnd; ++i) {
            Node* p = queue[i];
            std::printf("%d%c ", p->key, p->color == RED ? 'r' : 'b');
            if (p->left)
                queue[tail++] = p->left;
            if (p->right)
                queue[tail++] = p->right;
        }
        if (levelEnd < tail)
            std::printf("| ");
        head = levelEnd;
    }
    std::printf("\n");
}

// 三条不变量验证：根是黑的，没有红红相邻，各条路径黑节点一样多
int black_height_check(Node* n, bool& ok) {
    if (!n)
        return 1; // 空指针算黑的，贡献 1
    int lh = black_height_check(n->left, ok);
    int rh = black_height_check(n->right, ok);
    if (lh != rh)
        ok = false;
    return lh + (n->color == BLACK);
}
bool check_root_black() {
    return root->color == BLACK;
}
bool check_no_red_red(Node* n) {
    if (!n)
        return true;
    if (n->color == RED &&
        ((n->left && n->left->color == RED) || (n->right && n->right->color == RED)))
        return false;
    return check_no_red_red(n->left) && check_no_red_red(n->right);
}

void run_experiment_1() {
    std::printf("== 实验一：插入 1 到 7，逐个看修法 ==\n");
    for (int k = 1; k <= 7; ++k) {
        long long rotBefore = rotations, recBefore = recolors;
        insert(k);
        std::printf("插入 %d 之后（本步旋转 %lld 次，变色 %lld 次）\n", k, rotations - rotBefore,
                    recolors - recBefore);
        print_levels(root);
    }
}

void run_experiment_2(const char* name, int lo, int hi, int step) {
    root = nullptr;
    rotations = recolors = maxRotPerInsert = 0;
    for (int i = lo; step > 0 ? i <= hi : i >= hi; i += step)
        insert(i);
    bool ok = true;
    int bh = black_height_check(root, ok);
    std::printf("%s  高度=%d 旋转=%lld 变色=%lld 单次插入旋转最大=%lld\n", name, height(root),
                rotations, recolors, maxRotPerInsert);
    std::printf("  根是黑的=%s 没有红红相邻=%s 各路径黑节点一样多=%s（黑高 %d）\n",
                check_root_black() ? "是" : "否", check_no_red_red(root) ? "是" : "否",
                ok ? "是" : "否", bh);
}

int main() {
    run_experiment_1();
    std::printf("\n== 实验二：一千个节点，红黑树自己量 ==\n");
    run_experiment_2("顺序插入 1..1000", 1, 1000, +1);
    run_experiment_2("倒序插入 1000..1", 1000, 1, -1);
    std::printf("性质的上限 2*log2(n+1)，n=1000 时是 %.1f\n", 2 * std::log2(1001.0));
    return 0;
}
