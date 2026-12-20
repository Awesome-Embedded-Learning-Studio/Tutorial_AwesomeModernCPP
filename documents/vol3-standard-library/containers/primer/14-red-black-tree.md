---
title: "红黑树：五条性质"
description: "数据结构 primer 第十四篇。AVL 每个节点记高度、每步都查平衡因子，std::map 底下却没有选它，选了只给节点涂颜色的红黑树。本篇讲五条性质能把树高限制在什么范围里，插入之后看叔叔是红是黑决定变色还是旋转。手写红黑树实测：按顺序插入 1 到 1000，树高 17，旋转 983 次，变色修复 978 回，单次插入旋转的实测最大值是 1 次，三条不变量逐项验证通过，对照上一篇 AVL 的高 10 与 990 次旋转。"
chapter: 7
order: 14
tags:
  - host
  - cpp-modern
  - 容器
  - 基础
  - 入门
  - intermediate
difficulty: intermediate
platform: host
reading_time_minutes: 10
prerequisites:
  - "旋转：把歪的树扶正"
related:
  - "AVL 还是红黑树"
  - "map 与 set 深入：红黑树、异构查找与节点句柄"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 红黑树：五条性质

上一篇 [旋转：把歪的树扶正](13-rotation-avl.md) 里咱们亲手种的 AVL 树管得很紧：每个节点随身记一个高度，插完沿途重算，左右高度差一到 2 就立刻动手转。管得紧，树就矮，一千个节点压到 10 层，代价是 990 次旋转，外加每个节点多出的高度字段和沿途的重算。可您翻开标准库一看，cppreference 的 `std::map` 页面 <RefLink :id="1" preview="cppreference, std::map 页面" /> 写着它通常实现为红黑树，libstdc++ 里那棵树的类型名就叫 `_Rb_tree`。天天在用的 map，底下没有选管得紧的 AVL，选了一个不给节点记高度、只给节点涂颜色的结构。

颜色凭什么管得住一棵树？咱们本篇就答一个问题：五条性质能把树高限制在什么范围里，插入之后怎么把违反的性质修回去，修的两种手段各自花多少力气。NIST 的算法词典 <RefLink :id="2" preview="NIST 词典 red-black tree 条目" /> 给红黑树下的定义很短，说它是一棵接近平衡的树，靠每个节点多出的一个二进制位维持平衡，这个位给节点涂上红或黑，名字由此而来。命名和解释出自 Guibas 与 Sedgewick，前身是 Rudolf Bayer 1972 年的对称二叉 B 树，来历的细节，本系列后面的 [红黑树与 B 树：Bayer 的两篇](22-history-red-black-b-tree.md) 另有一篇专文讲，咱们只管它怎么运转。

## 五条性质数的都是颜色

AVL 的约束写在高度上，红黑树把约束挪到颜色上。咱们把教科书上的条件摆出来，一共五条：每个节点非红即黑，根是黑的，每个叶子（也就是空指针）算黑的，红节点的两个孩子都是黑的（红红不能相邻），从任一节点到它下面每个叶子，路径上黑节点的个数一样多。最后一条咱们给它起了个顺口的名字叫黑高一致，它跟红红不相邻合在一起，就是全树的约束来源。

为什么五条能把树高限制住，咱们慢慢推。一条路径上黑节点个数固定，红节点又不能挨着排，一条路里红节点至多跟黑节点一样多，于是最长路径的长度至多是黑高的两倍。最短路径全是黑节点，长度就是黑高，所以最长路不超过最短路的两倍，树高不超过节点个数加一取以 2 为底的对数再乘二，词典的形式化定义写的就是 <RefLink :id="2" preview="NIST 词典 red-black tree 条目，高度上限" />，n 个内部节点的红黑树高度至多 2log2(n+1)，n 等于 1000 时上限约 20 层。约束松了，上限也松了：AVL 压到 10 层的树，红黑树给到 17 层，词典里还有一句现成的评语 <RefLink :id="2" preview="NIST 词典 red-black tree 条目，AVL 至少一样平衡的评语" />，AVL 树至少跟红黑树一样平衡。

颜色长在树上是什么样，咱们拿一棵真树看。图里这棵是下面实验一插完 1 到 7 的实物，五条性质逐条都能对上，中序读出来还是 1 到 7，颜色不碰次序，二叉搜索树的约束原样还在。

![一棵合法的红黑树，从根到各空位的路径黑节点都是 3 个](./asset/14-red-black-tree/properties.drawio)

## 插入进来涂红色，修不修看叔叔的脸色

修复的逻辑咱们从涂色聊起。新节点一进门就涂红色：涂黑必然违黑高一致，因为空位算黑的，插进来的黑节点会让自己所在路径的黑高多出一截。涂红只可能违红红不相邻，毛病修起来轻。代码里插入的走法和 [二叉搜索树：有序为什么要长在树上](12-binary-search-tree.md) 里的普通树一样沿树下行，挂上新节点之后交给修复函数，代码里的 `z` 是刚插进来的新节点，`recolors` 是给变色次数计数的变量，实验二要报它：

```cpp
void fix_after_insert(Node*& root, Node* z) {
    while (z->parent && z->parent->color == RED) {
        Node* g = z->parent->parent;                       // 爷爷一定在：红父亲意味着爷爷存在
        Node* u = (g->left == z->parent) ? g->right : g->left;  // 叔叔
        if (u && u->color == RED) {
            // 叔叔是红的：变色案，父、叔涂黑，爷爷涂红，问题往上推两层
            z->parent->color = BLACK;
            u->color         = BLACK;
            g->color         = RED;
            ++recolors;
            z = g;
        } else {
            // 叔叔是黑的（空指针同样算黑）：旋转案，转法同 AVL 的单旋双旋
            if (g->left == z->parent) {
                if (z == z->parent->right) { z = z->parent; rotate_left(root, z); }   // 左右型，对孩子左旋
                z->parent->color = BLACK;
                g->color         = RED;
                rotate_right(root, g);                                                // 对爷爷右旋
            } else {
                if (z == z->parent->left) { z = z->parent; rotate_right(root, z); }   // 右左型，对孩子右旋
                z->parent->color = BLACK;
                g->color         = RED;
                rotate_left(root, g);                                                 // 对爷爷左旋
            }
        }
    }
    root->color = BLACK;   // 收尾：根补回黑色
}
```

循环的条件您读一遍就清楚：父亲也是红的才动手，父亲是黑的了事，新节点涂红落在黑父亲底下，什么都不用动。父亲红就违了红红不相邻，咱们动手之前看一眼叔叔，叔叔是父亲同层的兄弟，修法分成两案。叔叔是红的走变色案：父亲和叔叔涂黑，爷爷涂红，父亲这边平息了，可爷爷变红，矛盾往上推两层，`z` 换成爷爷接着循环。变色案一趟只改三个颜色位，一根指针都不碰。

![叔叔是红的时候变色前后：父和叔涂黑、爷爷涂红，问题上推](./asset/14-red-black-tree/uncle-red.drawio)

叔叔是黑的走旋转案，转的就是上一篇咱们练熟的两个旋转，动作一个字不差，插入落点在外侧转一次，落在内侧对孩子转一下再对爷爷转一下，跟 AVL 的单旋双旋对应。转完顺手把提上来的节点涂黑、降下去的涂红，黑高在旋转前后不变化。旋转案有个好性质，咱们看代码结构就能读出来：旋转案走完循环必定结束，案内至多两次旋转，所以单次插入的旋转次数至多是 2，剩下的修活全由变色案包了。

![叔叔是黑的时候旋转前后：左旋一次，2 升 1 降，新根涂黑](./asset/14-red-black-tree/uncle-black.drawio)

<StructureTrace kind="rb">

![逐层打印插入 1 到 7 后的红黑树，插入 3、5、7 时各左旋一次，插入 4、6 时变色修复](./asset/14-red-black-tree/trace.png)

</StructureTrace>

## 两个实验修法看得见，数字对着 AVL 念

光读代码您可能不信两案都会出场，咱们让它们自己站出来。完整程序在 `code/examples/vol3/primer_14_rbtree.cpp`，实验一按顺序插入 1 到 7，每插一个按层打印树，红的标 r、黑的标 b，顺手报出这一回用了哪一案。实验二拿同一副插入代码量一千个节点，再逐项验证三条不变量。编译运行，输出如下：

```terminal
$ g++ -std=c++23 -O2 code/examples/vol3/primer_14_rbtree.cpp -o /tmp/primer_14_rbtree && /tmp/primer_14_rbtree
== 实验一：插入 1 到 7，逐个看修法 ==
插入 1 之后（本步旋转 0 次，变色 0 次）
1b
插入 2 之后（本步旋转 0 次，变色 0 次）
1b | 2r
插入 3 之后（本步旋转 1 次，变色 0 次）
2b | 1r 3r
插入 4 之后（本步旋转 0 次，变色 1 次）
2b | 1b 3b | 4r
插入 5 之后（本步旋转 1 次，变色 0 次）
2b | 1b 4b | 3r 5r
插入 6 之后（本步旋转 0 次，变色 1 次）
2b | 1b 4r | 3b 5b | 6r
插入 7 之后（本步旋转 1 次，变色 0 次）
2b | 1b 4r | 3b 6b | 5r 7r

== 实验二：一千个节点，红黑树自己量 ==
顺序插入 1..1000  高度=17 旋转=983 变色=978 单次插入旋转最大=1
  根是黑的=是 没有红红相邻=是 各路径黑节点一样多=是（黑高 10）
倒序插入 1000..1  高度=17 旋转=983 变色=978 单次插入旋转最大=1
  根是黑的=是 没有红红相邻=是 各路径黑节点一样多=是（黑高 10）
性质的上限 2*log2(n+1)，n=1000 时是 19.9
```

咱们把实验一的现场念给您听。插 1 和 2 什么都不用修，2 落在黑父亲 1 的右边，涂红就完事。插 3 麻烦来了，3 涂红落在红父亲 2 底下，红红相邻，叔叔的位置是空指针，算黑的，走旋转案，对 1 左旋一次，2 顶上当根、涂黑，1 降下去涂红，树形回复合法。插 4 反过来，它的父亲 3 涂红，叔叔 1 也涂红，走变色案，父叔涂黑、爷爷涂红再补根，一根指针没动。旋转案出了三回，变色案出了两回，图里的两张前后对照，变色的一张对应插 4，旋转的一张对应插 3。

实验二的数字咱们跟上一篇的 AVL 并排念：同样按顺序插入 1 到 1000，AVL 高 10、转 990 次，红黑树高 17、转 983 次，旋转的次数差得不多，树高了一些，查一个 key 多走几步。省下来的力气花在哪，输出给了答案：978 回变色修复，每回改三个颜色位，连一根指针都不碰，按代码看动的比旋转少。倒序插入量出来的四个数跟顺序一模一样，单次插入的旋转次数从头到尾没超过 1，代码结构给出的至多 2 次的上限，实测没摸到。三条不变量在两种顺序下都验证通过，黑高 10，17 层的树离词典的 20 层上限也还有余量。转得少不少这样的话题咱们按下不写，红黑树跟 AVL 的完整取舍，本系列后面的 [AVL 还是红黑树](28-avl-vs-red-black.md) 专门摆证据。

## map 底下就是它

上述零件标准库全都带着，咱们在 libstdc++ 里翻到实物。`bits/stl_tree.h` <RefLink :id="3" preview="GNU libstdc++, stl_tree.h, 2026" /> 第 105 行是 `enum _Rb_tree_color { _S_red = false, _S_black = true }`，颜色就用一个布尔位存。第 107 到 114 行是节点基类 `_Rb_tree_node_base`，除了 [二叉搜索树：有序为什么要长在树上](12-binary-search-tree.md) 里普通树节点就有的左右孩子，多出来的正是一个颜色位 `_M_color` 和一根指回父亲的 `_M_parent`，父亲那根指针就是修复循环里往上看叔叔用的。插入之后负责修树的函数叫 `_Rb_tree_insert_and_rebalance`，声明在第 524 行，签名是插入位置、新节点、父亲节点加一个树头引用，树头是 libstdc++ 挂在树顶的一个哨兵节点，自己不存元素，记着根和最左、最右的节点，头文件里 `struct _Rb_tree_header` 在第 166 行，成员 `_M_header` 在第 168 行。函数体不在随安装的头文件里，编进了 libstdc++ 库本体。map 与 set 的用法本卷 [map 与 set 深入：红黑树、异构查找与节点句柄](../06-map-set-deep-dive.md) 收着，本篇碰的只是底下的实现。

标准为什么挑了红黑树，本篇只点一句：这一篇的实验只量了插入，旋转次数和 AVL 差不多，多出来的是变色。删除时谁修起来更省，这篇没量，完整的证据在本系列后面那篇 [AVL 还是红黑树](28-avl-vs-red-black.md) 里摆，您要是急着下判断，把实验二量出的四个数记牢再说。

## 下一篇接什么

有序的树到这儿讲完了，颜色也好高度也好，管的都是全树的秩序。下面换一种只管谁最大谁最小的结构，它把一棵完全二叉树直接摁进数组里，连指针都省了，咱们在 [堆：数组里的完全二叉树](15-heap.md) 见。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::map"
    publisher="cppreference.com"
    chapter="页面写明 map 通常实现为红黑树"
    url="https://en.cppreference.com/w/cpp/container/map"
  />
  <ReferenceItem
    :id="2"
    author="Paul E. Black (ed.)"
    title="red-black tree, Dictionary of Algorithms and Data Structures"
    publisher="NIST"
    :year="2026"
    chapter="2026 为访问年份，定义（每节点一个额外二进制位涂色）、高度上限 2log2(n+1)、别名 symmetric binary B-tree、命名出自 Guibas 与 Sedgewick、前身是 Rudolf Bayer 1972 年的对称二叉 B 树、AVL 至少一样平衡的评语"
    url="https://xlinux.nist.gov/dads/HTML/redblack.html"
  />
  <ReferenceItem
    :id="3"
    author="GNU libstdc++"
    title="stl_tree.h"
    publisher="GNU GCC"
    :year="2026"
    chapter="行号按 GCC 16 的头文件数，颜色枚举在第 105 行，节点基类 _Rb_tree_node_base 在第 107 到 114 行，_Rb_tree_insert_and_rebalance 声明在第 524 行"
    url="https://github.com/gcc-mirror/gcc/blob/master/libstdc++-v3/include/bits/stl_tree.h"
  />
</ReferenceCard>
