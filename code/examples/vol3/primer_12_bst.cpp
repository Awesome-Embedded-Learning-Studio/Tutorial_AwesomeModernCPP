// 数据结构 primer 第 12 篇在线示例：二叉搜索树的约束、中序遍历、插入顺序与 std::map
// 三个实验对应文中三段围栏，洗乱一律用 std::mt19937 固定种子 42，重跑结果相同。
#include <algorithm>
#include <iostream>
#include <map>
#include <random>
#include <vector>

struct Node {
    int key;
    Node* left = nullptr;
    Node* right = nullptr;
};

// 最简单的二叉搜索树：节点只带 key 和左右两个指针。
// 比较计数的口径：插入路上每层记一次，走到空位、决定挂左还是挂右的那一次也记。
class Bst {
  public:
    void insert(int key) {
        int cmp = 0;
        Node* cur = root_;
        Node* parent = nullptr;
        bool left = false;
        while (cur != nullptr) {
            ++cmp;
            parent = cur;
            if (key < cur->key) {
                cur = cur->left;
                left = true;
            } else {
                cur = cur->right;
                left = false;
            }
        }
        ++cmp; // 决定新节点挂在哪个空位，同样是一次大小判断
        Node* node = new Node{key};
        if (parent == nullptr) {
            root_ = node;
        } else if (left) {
            parent->left = node;
        } else {
            parent->right = node;
        }
        total_comparisons_ += cmp;
        last_comparisons_ = cmp;
    }

    // 查找与插入走同一条路，沿途把比过的 key 报出来
    void find_trace(int key, std::ostream& os) const {
        Node* cur = root_;
        int cmp = 0;
        bool found = false;
        while (cur != nullptr) {
            ++cmp;
            if (key < cur->key) {
                os << "比 " << cur->key << "，" << key << " 小，走左边\n";
                cur = cur->left;
            } else if (cur->key < key) {
                os << "比 " << cur->key << "，" << key << " 大，走右边\n";
                cur = cur->right;
            } else {
                found = true;
                break;
            }
        }
        os << (found ? "找到" : "没找到") << " " << key << "，共比 " << cmp << " 次\n";
    }

    void inorder(std::vector<int>& out) const { inorder(root_, out); }

    int height() const { return height(root_); }
    long long total_comparisons() const { return total_comparisons_; }
    int last_comparisons() const { return last_comparisons_; }

  private:
    static void inorder(Node* n, std::vector<int>& out) {
        if (n == nullptr)
            return;
        inorder(n->left, out);
        out.push_back(n->key);
        inorder(n->right, out);
    }
    static int height(Node* n) {
        if (n == nullptr)
            return 0;
        return 1 + std::max(height(n->left), height(n->right));
    }

    Node* root_ = nullptr;
    long long total_comparisons_ = 0;
    int last_comparisons_ = 0;
};

int main() {
    std::cout << "== 实验一：左小右大与中序 ==\n";
    Bst t;
    for (int k : {50, 30, 70, 20, 40, 60, 80})
        t.insert(k);
    std::cout << "插入顺序: 50 30 70 20 40 60 80\n";
    std::vector<int> walk;
    t.inorder(walk);
    std::cout << "中序遍历:";
    for (int k : walk)
        std::cout << ' ' << k;
    std::cout << '\n';
    t.find_trace(60, std::cout);

    std::cout << "\n== 实验二：插入顺序决定形状 ==\n";
    Bst sorted;
    for (int k = 1; k <= 1000; ++k)
        sorted.insert(k);
    std::cout << "按顺序插入 1..1000: 高度=" << sorted.height()
              << " 插入总比较=" << sorted.total_comparisons()
              << " 最后一个key比较=" << sorted.last_comparisons() << '\n';
    std::vector<int> keys(1000);
    for (int i = 0; i < 1000; ++i)
        keys[i] = i + 1;
    std::mt19937 gen(42);
    std::shuffle(keys.begin(), keys.end(), gen);
    Bst shuffled;
    for (int k : keys)
        shuffled.insert(k);
    std::cout << "洗乱后插入(种子42):  高度=" << shuffled.height()
              << " 插入总比较=" << shuffled.total_comparisons()
              << " 最后一个key比较=" << shuffled.last_comparisons() << '\n';

    std::cout << "\n== 实验三：std::map 的顺序与插入顺序无关 ==\n";
    std::map<int, int> m;
    for (int k : keys)
        m[k] = k;
    std::cout << "洗乱插入 1000 个 key 后遍历\n";
    std::cout << "前十个:";
    int n = 0;
    for (const auto& [k, v] : m) {
        std::cout << ' ' << k;
        if (++n == 10)
            break;
    }
    std::cout << "\n后十个:";
    n = 0;
    for (auto it = m.lower_bound(991); it != m.end(); ++it) {
        std::cout << ' ' << it->first;
    }
    std::cout << '\n';
    return 0;
}
