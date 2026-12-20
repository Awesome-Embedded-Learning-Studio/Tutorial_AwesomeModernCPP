---
title: "堆：数组里的完全二叉树"
description: "数据结构 primer 第十五篇。前两篇的树管全树有序，堆把秩序收窄到一件事，最大的永远在根上，其余元素之间不排序。本篇从父亲不小于孩子的约束讲到数组下标算术（左孩子 2i+1，右孩子 2i+2，父亲 (i−1)/2），手写十行上浮与下沉走一遍入堆出堆，再用带计数的比较器量建堆：同一批升序输入，std::make_heap 与逐个 push_heap 的比较次数相差十倍，换成降序输入逐个插入反而更省，而 make_heap 始终是线性的。"
chapter: 7
order: 15
tags:
  - host
  - cpp-modern
  - 容器
  - 基础
  - 入门
  - beginner
difficulty: beginner
platform: host
reading_time_minutes: 8
prerequisites:
  - "二叉搜索树：有序为什么要长在树上"
  - "动态数组：一块会搬家的内存"
related:
  - "怎么选：一张表收尾"
  - "容器适配器：stack、queue、priority_queue 是怎么「包」出来的"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 堆：数组里的完全二叉树

上一篇 [红黑树：五条性质](14-red-black-tree.md) 讲完颜色怎么把一棵树限制在两倍对数的高度里，颜色也好高度也好，管的都是全树的秩序。您回头数数手头的活，好些根本用不上全序。任务调度每次取当前最急的任务，排行榜每次取当前最高的分数，Top-K 每次取前几个，答案都落在同一个位置上，最大值。为取它而养一整棵有序树，插入要找位置，删除要补空位，力气花在了用不上的秩序上。

笔者把堆看成只做减法的树。它把管秩序的范围收窄到一件事，最大的永远在根上，其余元素之间谁大谁小，堆一概不管。形状上它挑了完全二叉树，一层一层从左往右排满，正好能摁进数组，一个指针都不用。完整程序在 `code/examples/vol3/primer_15_heap.cpp`，三个实验合在一个程序里，输出整体如下，后面几节逐段看。

```terminal
$ g++ -std=c++23 -O2 -Wall code/examples/vol3/primer_15_heap.cpp -o /tmp/primer_15_heap && /tmp/primer_15_heap
== 实验一：数组就是树 ==
建堆前: 3 1 4 1 5 9 2 6
建堆后: 9 6 4 1 5 3 2 1
  层 0：[0]9
  层 1：[1]6 [2]4
  层 2：[3]1 [4]5 [5]3 [6]2
  层 3：[7]1
父亲不小于孩子：全部通过
  下标0：父亲无，自己是根（下标0） 左孩子6（下标1） 右孩子4（下标2）
  下标1：父亲9（下标0） 左孩子1（下标3） 右孩子5（下标4）
  下标2：父亲9（下标0） 左孩子3（下标5） 右孩子2（下标6）
  下标3：父亲6（下标1） 左孩子1（下标7） 右孩子无（下标8）
  下标4：父亲6（下标1） 左孩子无（下标9） 右孩子无（下标10）
  下标5：父亲4（下标2） 左孩子无（下标11） 右孩子无（下标12）
  下标6：父亲4（下标2） 左孩子无（下标13） 右孩子无（下标14）
  下标7：父亲1（下标3） 左孩子无（下标15） 右孩子无（下标16）

== 实验二：上浮和下沉 ==
插入 10，放进末尾下标 8，开始上浮
  10(下标8) 比父亲 1(下标3) 大，换上去
  10(下标3) 比父亲 6(下标1) 大，换上去
  10(下标1) 比父亲 9(下标0) 大，换上去
上浮完: 10 9 4 6 5 3 2 1 1
出堆：根拿走，末尾的 1 放到根上，开始下沉
  取走的是根上原来的 10
  1(下标0) 比较大的孩子 9(下标1) 小，换下去
  1(下标1) 比较大的孩子 6(下标3) 小，换下去
下沉完: 9 6 4 1 5 3 2 1
刚才出堆拿到的元素是 10

== 实验三：建堆是线性的 ==
升序 1..100000：make_heap 比较 149988 次，逐个 push_heap 比较 1468946 次
降序 100000..1：make_heap 比较 199983 次，逐个 push_heap 比较 99999 次
```

## 约束只有一条：父亲不比孩子小

咱们把约束写到最短，最大堆里每个节点都不小于它的两个孩子，兄弟之间不比，左右两棵子树之间也不比。推两步就到根上。任何一个节点都压着它子树里的全部元素，根没有父亲，压着的就是整个数组，所以最大值永远住在下标 0，读一个格子就拿到，一次比较都不花。代价挪到了别处，找第二大的、找任意的元素，堆给不出捷径，有序树那套中序遍历在堆上也不成立。只要您的问题一直是取当前最大，减掉的全序就是白赚的便宜。

## 数组就是树：下标当指针用

完全二叉树是树里最守纪律的形状。上面一层排满了，下一层才添新节点，添也只从左往右添。编号按层序从 0 数起，编号一定，亲缘关系就成了算术，下标 i 的左孩子是 2i+1，右孩子是 2i+2，父亲是 (i−1)/2。围栏里实验一拿 8 个元素的 `{3,1,4,1,5,9,2,6}` 建堆，建完把数组按层摆成树、逐对检查约束、再打印每个下标的亲人，咱们照着输出画一张图。

![八个格子的数组对应四层完全二叉树，下标 7 是下标 3 的左孩子](./asset/15-heap/array-as-tree.drawio)

输出里那行“父亲不小于孩子：全部通过”是程序逐对算出来的。咱们看每个下标打印的父亲和孩子的下标，跟公式一条条都对得上。连续存储加固定公式，找任意亲人都是一次乘加。链表找元素得顺着指针一路问路（[插删只改指针](03-linked-list-insert-erase.md) 里的走法），数组版连问路都省了。

## 上浮与下沉：进出都沿树高走

入堆和出堆，两个动作刚好互为镜像。入堆把新元素放进末尾，跟父亲比，比父亲大就交换，一路往上，咱们管它叫上浮。出堆把根拿走，末尾元素顶到根，跟较大的孩子比，比孩子小就交换，一路往下，叫下沉。树高是 log n，上浮和下沉至多走树高那么多步，所以两个操作都是 O(log n)。上浮的代码压在十行以内，比的就是当前节点和它的父亲（完整程序里另有几行打印路径的日志，这里省去了）。

```cpp
void sift_up(std::vector<int>& v, std::size_t i) {
    while (i > 0) {
        std::size_t p = (i - 1) / 2;
        if (v[p] < v[i]) { std::swap(v[i], v[p]); i = p; }
        else break;
    }
}
```

下沉多一步挑孩子，咱们得跟较大的那个换，换给较小的那个，堆约束马上就被另一边踩坏。

```cpp
void sift_down(std::vector<int>& v, std::size_t i) {
    const std::size_t n = v.size();
    while (true) {
        std::size_t l = 2 * i + 1, r = 2 * i + 2;
        if (l >= n) break;
        std::size_t big = l;
        if (r < n && v[l] < v[r]) big = r;
        if (v[i] < v[big]) { std::swap(v[i], v[big]); i = big; }
        else break;
    }
}
```

围栏里实验二把两个动作各跑了一遍，您对着输出看。往实验一建好的堆里插 10，它从末尾下标 8 出发，三次换位浮到根，一路上压过了父亲 1、6、9。出堆反过来，10 取走，末尾的 1 顶上根，两次换位沉到下标 3 停住，沉的原因是它到那儿已经压得住孩子了。

![插入 10 一路换上去（左），出堆时末尾的 1 顶到根再换下来（右）](./asset/15-heap/up-and-down.drawio)

<StructureTrace kind="heap" />

## 建堆：一次成型与逐个插入

建堆要花多少比较，咱们不猜，拿带计数的比较器量。同一批升序的 1 到 100000，一份交给 `std::make_heap` 一把建好，一份逐个 `push_heap` 插进去，围栏里两个数差十倍。降序输入更有意思，逐个插入只用了升序情形的零头，原因在输入本身，降序数组本来就是一个合法的最大堆，每个新元素都是当前最小的，插进去连一步上浮都走不了。`make_heap` 不吃输入的脾气，两种顺序量出来都是线性形态。逐个插入的代价取决于输入长什么样，取最大这个任务要是从一批已有的数据开场，一把建好划算得多。

cppreference 的 `std::make_heap` 页 <RefLink :id="1" preview="cppreference, std::make_heap 页面" /> 写它 “Constructs a heap out of the target range [first, last)”，复杂度一行是 “At most 3N comparisons using operator<”，以 N = std::distance(first, last) 计。3N 是上限，咱们量出的比较数离它远得很，线性落到实处。`std::push_heap` 页 <RefLink :id="2" preview="cppreference, std::push_heap 页面" /> 写 “Inserts the element at the position last - 1 into the heap [first, last - 1)”，复杂度 “At most log(N) comparisons”，插 N 回每回上限 log N，N log N 的形态跟量出的差距始终对得上。`std::pop_heap` 页 <RefLink :id="3" preview="cppreference, std::pop_heap 页面" /> 描述出堆，根和末尾一换，写的是 “Removes the first element from the non-empty heap … by swapping the value at first and the value at last - 1”，换完之后 “The heap after the removal will be [first, last - 1)”，复杂度 “At most 2log(N) comparisons”，跟手写版下沉的步数一致。三套算法都住在 `<algorithm>` 里，C++98 就进了标准，本篇按 C++11 用。

## priority_queue 就是这套操作包了个壳

标准库把上面的动作原样封成了容器。cppreference 的 `std::priority_queue` 页 <RefLink :id="4" preview="cppreference, std::priority_queue 页面" /> 说它是容器适配器，提供最大元素的常数时间查找，代价是对数级的插入和取出，模板参数默认 `Container = std::vector<T>`、比较器默认 `std::less`。成员函数的说明直接落在堆算法上，push 的等效调用是 `c.push_back(value); std::push_heap(c.begin(), c.end(), comp);`，pop 的等效调用是 `std::pop_heap(c.begin(), c.end(), comp); c.pop_back();`。您调它的 push 和 pop，底下跑的就是上面手写的上浮和下沉。用法细节、怎么换底层容器、C++23 加的 push_range，本卷 [容器适配器：stack、queue、priority_queue](../09-container-adapters.md) 收着，本篇点到为止。

想把堆摊平成升序序列，咱们在 `<algorithm>` 里还能找到一个 `std::sort_heap`，名字就是答案。背后是堆排序，Williams 1964 年那篇论文，来历在 [堆：Williams 与 Floyd 的 1964](23-history-heap.md) 里有交代。左式堆、二项堆、斐波那契堆一类变体，本篇不碰。

这一篇的三个实验，您可以在线亲手跑一遍，三个实验合在同一个程序里，实验三那两行比较次数值得多瞧两眼。

<OnlineCompilerDemo
  title="堆三实验：数组即树、上浮下沉、建堆比较次数"
  source-path="code/examples/vol3/primer_15_heap.cpp"
  description="您在线跑一遍：文中三个实验合在这一个程序里。别的标准库实现给出的比较次数可以不同，两种建法的相对关系不变。"
  allow-run
/>

## 下一篇接什么

到这里数组、链表、栈和队列、环形缓冲区、deque、哈希表、搜索树、红黑树、堆都见了面，各管各的事。挑哪一个，要看您手里的查询长什么样，本系列后面的 [怎么选：一张表收尾](16-how-to-choose.md) 拿一张表把它们排在一起，对着场景下判断。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::make_heap"
    publisher="cppreference.com"
    chapter="页面原话 “Constructs a heap out of the target range [first, last)”，复杂度 “At most 3N comparisons using operator<”"
    url="https://en.cppreference.com/w/cpp/algorithm/make_heap"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::push_heap"
    publisher="cppreference.com"
    chapter="页面原话 “Inserts the element at the position last - 1 into the heap [first, last - 1)”，复杂度 “At most log(N) comparisons”"
    url="https://en.cppreference.com/w/cpp/algorithm/push_heap"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::pop_heap"
    publisher="cppreference.com"
    chapter="页面原话换根与下沉的描述，复杂度 “At most 2log(N) comparisons”"
    url="https://en.cppreference.com/w/cpp/algorithm/pop_heap"
  />
  <ReferenceItem
    :id="4"
    author="cppreference.com"
    title="std::priority_queue"
    publisher="cppreference.com"
    chapter="容器适配器，最大元素常数时间可读、插入取出对数级，默认底层容器 std::vector，push 与 pop 的等效调用落在 push_heap 与 pop_heap 上"
    url="https://en.cppreference.com/w/cpp/container/priority_queue"
  />
</ReferenceCard>
