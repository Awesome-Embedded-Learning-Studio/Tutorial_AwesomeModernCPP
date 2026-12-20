---
title: "栈与队列：收窄接口的数组"
description: "数据结构 primer 第六篇。栈与队列是把动态数组或链表的接口收窄出来的：栈拿数组尾部当唯一开口，入栈出栈对应 vector 的 push_back 与 pop_back，裸 vector 输出 4、3、2、1。队列要两头开口，而 std::vector 没有 pop_front，std::queue<int, std::vector<int>> 编译失败，报错直指 pop_front。标准库两个适配器的默认底层都是 std::deque，出处为 cppreference 的 stack 与 queue 模板参数表。"
chapter: 7
order: 6
tags:
  - host
  - cpp-modern
  - 容器
  - 基础
  - 入门
  - beginner
difficulty: beginner
platform: host
reading_time_minutes: 7
prerequisites:
  - "动态数组：一块会搬家的内存"
  - "插删只改指针"
related:
  - "环形缓冲区：绕一圈的数组"
  - "容器适配器：stack、queue、priority_queue 是怎么「包」出来的"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 栈与队列：收窄接口的数组

链表四篇在上一篇把 splice 讲完，底层材料的家底咱们已经摸清了。上一篇的结尾留了个新视角：往数组或者链表上收窄接口。收窄出来的两个东西您天天听人念叨，栈和队列。等一下，它们算是跟数组、链表并列的新存法吗。咱们本篇要立的就是这个判断：不是。栈和队列没有自己的内存布局，它们还是拿动态数组或者链表当底子，只是把能做的操作砍到只剩几个，栈只留一头进出，队列留两头。接口窄了，用的人想错都错不了，这就是收窄换来的好处。

好处具体在哪，得拿代码看。咱们把栈和队列分开看，看它们的开口长在哪，再看标准库替您选了什么底子。

## 栈就是数组的尾巴

栈排在头一个讲。它只许从一头进出，最后压进去的，退出来的时候轮到它排头一个，英文管它叫 LIFO。咱们本篇不请 `std::stack` 出场，直接拿裸的 `std::vector<int>` 当栈使：压入用 `push_back`，退出用 `pop_back`，压四个数进去再逐个退出来，看顺序对不对。

```cpp
#include <iostream>
#include <vector>

int main() {
    std::vector<int> s;
    for (int x : {1, 2, 3, 4}) {
        s.push_back(x);
        std::cout << "push_back " << x << "  之后尾部是 " << s.back() << "\n";
    }
    std::cout << "逐个 pop_back：" << "\n";
    while (!s.empty()) {
        std::cout << "  出来 " << s.back() << "\n";
        s.pop_back();
    }
    return 0;
}
```

```terminal
$ g++ -std=c++23 -O2 exp1_lifo.cpp -o exp1
$ ./exp1
push_back 1  之后尾部是 1
push_back 2  之后尾部是 2
push_back 3  之后尾部是 3
push_back 4  之后尾部是 4
逐个 pop_back：
  出来 4
  出来 3
  出来 2
  出来 1
```

输出的顺序正是 4、3、2、1。咱们看两秒就明白：栈的开口和数组的尾部本来就是同一个位置。`push_back` 当入栈，`pop_back` 当出栈，两个动作都发生在尾部，两头拧成了一头。[动态数组：一块会搬家的内存](01-dynamic-array.md) 里咱们数过，尾部追加是摊还常数，cppreference 的 `std::vector::pop_back` 页 <RefLink :id="1" preview="cppreference, std::vector::pop_back 页面" /> 给尾部删除标的是常数，一出一进都不惊动别的元素，所以入栈是摊还常数，出栈是常数。栈天生长在数组尾巴上，您要是只用到栈的语义，连 `std::stack` 都可以不写，一个 vector 够用。

![栈：一列格子只开一头，进和出都走顶部](./asset/06-stack-and-queue/stack-tail.drawio)

## 队列要两个口，数组只有一头好使

把视角换到队列，麻烦立刻冒出来。队列两头都要开口：进的一头接新元素，出的那头放走最老的元素，头一个进去的头一个出来，英文管它叫 FIFO。咱们照着数组的脾气摆一下位置，进队照旧落在尾部，这半边没问题，`push_back` 摊还常数。出队却得发生在头部，动态数组头部出去一个元素，后面全体元素要左移一格补洞，是货真价实的 O(n)。头插要挪全体这件事，[插删只改指针](03-linked-list-insert-erase.md) 里咱们量过，头删同理，[动态数组：一块会搬家的内存](01-dynamic-array.md) 讲过删除之后后面的元素左移补洞。

![队列：尾部进头部出，头部出去一格全体左移](./asset/06-stack-and-queue/queue-shift.drawio)

咱们把代价算得再细一点。队列活跃的时候，出队和入队的次数大致相当，于是每一次出队都要付一笔 O(n) 的搬家费，整个队列的吞吐就被头部拖住了。底子还是动态数组，只是开口的位置从一头变成两头，数组的强项就只剩一半。您要拿数组直接做队列，出队这一步就是贵，这个判断在这里立住了。

<StructureTrace kind="ends" />

## vector 当不了 queue 的底层

光讲道理还不够硬，咱们让编译器自己开口。标准库把 `std::stack`、`std::queue` 这类套在别的容器外面、只露出几个操作的壳叫容器适配器。适配器允许您换掉它包着的底子，标准库的说法叫底层容器，咱们偏要指定 `std::vector` 给 `std::queue`，压一个数再出一次队，看看编译器放不放行。

```cpp
#include <queue>
#include <vector>

int main() {
    std::queue<int, std::vector<int>> q;
    q.push(1);
    q.pop();
    return 0;
}
```

咱们看编译命令和报错，报错全文不长。

```terminal
$ g++ -std=c++23 -O2 exp2_queue_vector.cpp -o exp2
In file included from /usr/include/c++/16/queue:72,
                 from exp2_queue_vector.cpp:1:
/usr/include/c++/16/bits/stl_queue.h: In instantiation of ‘void std::queue<_Tp, _Sequence>::pop() [with _Tp = int; _Sequence = std::vector<int>]’:
exp2_queue_vector.cpp:7:10:   required from here
    7 |     q.pop();
      |     ~~~~~^~
/usr/include/c++/16/bits/stl_queue.h:360:11: error: ‘class std::vector<int>’ has no member named ‘pop_front’
  360 |         c.pop_front();
      |         ~~^~~~~~~~~
```

报错停在 `pop_front` 上。咱们去 cppreference 对一对：`std::queue::pop` 页 <RefLink :id="2" preview="cppreference, std::queue::pop 页面" /> 写明，`pop` 的实现等效于调用底层容器的 `c.pop_front()`，而 `std::vector` 的成员列表里从头到尾没有 `pop_front` <RefLink :id="3" preview="cppreference, std::vector 页面" />，它压根提供不了头部删除。所以队列对底层容器的硬性要求是 `back()`、`front()`、`push_back()`、`pop_front()` 四个一个都不能缺，cppreference 的 `std::queue` 页 <RefLink :id="4" preview="cppreference, std::queue 页面" /> 把它们列在模板参数 `Container` 的说明里。咱们再看栈的要求，恰好宽松一截，只要 `back()`、`push_back()`、`pop_back()`，所以 `std::vector`、`std::deque`、`std::list` 都有资格当栈的底子。

## 标准库把两个适配器都架在 deque 上

那默认给的是什么。cppreference 的 `std::stack` 页 <RefLink :id="5" preview="cppreference, std::stack 页面" /> 和 `std::queue` 页 <RefLink :id="4" preview="cppreference, std::queue 页面" />，模板参数声明长得一模一样：`Container = std::deque<T>`。您不出手指定，标准库就替您选 `std::deque`。回看上一节的需求清单，deque 两头都能常数时间插删，栈要的尾部、队列要的头部加尾部，它一个全包了。为什么 deque 能两头都快，它内部怎么分块，那要留给两篇之后的 [deque 的分块](08-deque-blocks.md) 专门讲，本篇咱们只看选择本身。适配器的成员函数清单和用法细节，本卷 [容器适配器：stack、queue、priority_queue](../09-container-adapters.md) 里有全的，这里不再铺开。

## 留给下一篇的问题

咱们把本篇的证据拢一拢。栈落在数组尾部，入栈是摊还常数，出栈是常数，裸 vector 输出 4、3、2、1。队列要两头开口，数组头部出队要全体左移，是 O(n)，`std::vector` 没有 `pop_front`，拿它当 queue 的底子编译失败。标准库的默认答案两个都是 `std::deque`。

麻烦还剩一条没解决。队列这个形态您躲不开，任务排队、消息缓冲都是它，可手上的底子偏偏是块普通的数组。有没有办法让它出队的时候不用每次都挪全体。有，答案是把数组的首尾在概念上接成一个环，指针绕着圈走。下一篇讲 [环形缓冲区：绕一圈的数组](07-ring-buffer.md)，咱们把绕圈的写法摊开看。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::vector::pop_back"
    publisher="cppreference.com"
    chapter="复杂度 Constant"
    url="https://en.cppreference.com/w/cpp/container/vector/pop_back"
  />
  <ReferenceItem
    :id="2"
    author="cppreference.com"
    title="std::queue::pop"
    publisher="cppreference.com"
    chapter="pop 等效调用 c.pop_front()"
    url="https://en.cppreference.com/w/cpp/container/queue/pop"
  />
  <ReferenceItem
    :id="3"
    author="cppreference.com"
    title="std::vector"
    publisher="cppreference.com"
    chapter="成员函数列表中没有 pop_front"
    url="https://en.cppreference.com/w/cpp/container/vector"
  />
  <ReferenceItem
    :id="4"
    author="cppreference.com"
    title="std::queue"
    publisher="cppreference.com"
    chapter="模板参数 Container = std::deque<T>，底层容器须提供 front()、back()、push_back()、pop_front()"
    url="https://en.cppreference.com/w/cpp/container/queue"
  />
  <ReferenceItem
    :id="5"
    author="cppreference.com"
    title="std::stack"
    publisher="cppreference.com"
    chapter="模板参数 Container = std::deque<T>，栈在底层容器的尾部做推入与弹出"
    url="https://en.cppreference.com/w/cpp/container/stack"
  />
</ReferenceCard>
