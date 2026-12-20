---
title: "哈希函数：把 key 算成下标"
description: "数据结构 primer 第 9 篇。std::hash 把整数、字符串或任意类型的 key 变成一个 size_t，libstdc++ 对整数原样返回（宏定义在 functional_hash.h 第 118 到 125 行，int 的特化在第 157 行），再对桶数取模压进下标范围。实测 libstdc++ 默认策略下桶数是一串质数（13、29、59、127 起步），1000 个 100 的倍数对 100 取模全部落进下标 0，对 101 取模则铺满 101 个下标，手写 32 位 FNV-1a 与 std::hash<std::string> 对照。"
chapter: 7
order: 9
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
  - "动态数组：一块会搬家的内存"
  - "deque 的分块"
related:
  - "冲突：链地址与开放寻址"
  - "unordered_map 与 unordered_set 深入：哈希表、桶与自定义 hash"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 哈希函数：把 key 算成下标

上一篇结尾咱们留了个念头，deque 用除法和求余两步把下标算出来，已经是跳着找了，能不能连您亲手写的下标都省掉，让 key 自己算出自己的位置。前面几篇摆着两条老路，vector 和 deque 靠下标直接跳，链表拿着 key 比一比往前走。哈希表把跳着找再往前走一步：连下标都不要您给，让 key 自己算出位置。给它配一个哈希函数，函数吃进 key，回一个整数，表再拿算出来的整数对格子总数 N 取模，得到格子编号，查询只剩一次计算，后面的格子访问还是数组的老办法。

![一个 key 从哈希函数到格子的全程](./asset/09-hash-function/key-to-bucket.drawio)

冲突怎么解、表怎么长大，是后面两篇的事，本篇咱们只讲哈希函数本身。

## 标准库把现成的哈希函数备好了

接口小得出奇。`std::hash` 是个类模板，标准库给它备好了常见类型的特化，cppreference 的 std::hash 页 <RefLink :id="1" preview="cppreference, std::hash 页面" /> 列着全部不带 cv 限定的算术类型、枚举、指针、`std::nullptr_t`，外加 `std::string`、`std::string_view` 等一批库类型。每个特化是个函数对象，构造一个，拿 key 调用它，返回值是 `size_t`。咱们在实验里照它写，`std::hash<int>{}(17)`。

有一件事您得记牢。标准只保证同一次程序执行里，相同的 key 给出相同的哈希值。cppreference 页面的 Notes <RefLink :id="1" preview="cppreference, std::hash 页面" /> 写明，哈希函数除了满足 Hash 要求，不需要满足任何别的质量标准，有的实现干脆对整数用恒等映射，有的库还会往哈希里加盐防哈希拒绝服务攻击，实现之间、进程之间都不保证一致。所以哈希值算完就用，别写进文件，别存进数据库当数据。

咱们跑实验一，完整程序在 `code/examples/vol3/primer_09_hash_fn.cpp`：

```terminal
$ g++ -std=c++23 -O2 primer_09_hash_fn.cpp -o primer_09_hash_fn
$ ./primer_09_hash_fn 1
== std::hash<int> and std::hash<std::string> ==
hash(0) = 0  % 7 = 0
hash(1) = 1  % 7 = 1
hash(2) = 2  % 7 = 2
hash(17) = 17  % 7 = 3
hash("a") = 4993892634952068459  % 7 = 3
hash("b") = 10838281452030117757  % 7 = 0
hash("hello") = 2762169579135187400  % 7 = 4
hash("olleh") = 7066071907862712611  % 7 = 6
== unordered_map bucket_count growth ==
size = 1  bucket_count = 13
size = 2  bucket_count = 13
size = 3  bucket_count = 13
size = 5  bucket_count = 13
size = 8  bucket_count = 13
size = 13  bucket_count = 13
size = 21  bucket_count = 29
size = 34  bucket_count = 59
size = 55  bucket_count = 59
size = 89  bucket_count = 127
```

您也可以在线跑一遍，三个实验依次输出：

<OnlineCompilerDemo
  title="哈希函数现场：取值、取模与桶数生长"
  source-path="code/examples/vol3/primer_09_hash_fn.cpp"
  description="您在线跑一遍：三个实验依次输出。整数 key 的哈希值与 key 相同是 libstdc++ 的实现选择，桶数 13、29、59、127 全是质数，对 100 与 101 取模的对照也直接摆在屏幕上。"
  allow-run
/>

咱们逐行读一遍输出。整数 key 算出来的哈希值和 key 本身一模一样，0 给 0，17 给 17。字符串就完全是另一回事，“hello” 给出 2762169579135187400，只把字母倒过来写成 “olleh”，值就跳到 7066071907862712611，末列对 7 取模的结果也各不相同。

整数拿到原样返回的待遇，出处写在 libstdc++ 的头文件里。咱们翻开 `bits/functional_hash.h`，第 118 到 125 行有一个宏：

```cpp
#define _Cxx_hashtable_define_trivial_hash(_Tp) 	\
  template<>						\
    struct hash<_Tp> : public __hash_base<size_t, _Tp>  \
    {                                                   \
      size_t                                            \
      operator()(_Tp __val) const noexcept              \
      { return static_cast<size_t>(__val); }            \
    };
```

咱们再看第 157 行，拿它生成了 `int` 的特化，`operator()` 的函数体只有一句 `return static_cast<size_t>(__val)`，吃进什么给什么。恒等是有意的分工，cppreference 的 Notes <RefLink :id="1" preview="cppreference, std::hash 页面" /> 同样提到部分实现采用恒等哈希：哈希函数只管把 key 变成 `size_t`，下标怎么压进格子范围由哈希表自己管。表管到了什么程度，咱们到下一节看。

## 取模：把大整数压进下标范围

哈希值动辄是十几位的整数，可表里只有 N 个格子，最常见的压缩办法是对 N 取模，结果落在 0 到 N 减 1 之间。上面输出的末列就是拿 7 当模数算的。您自己动手时，模数就是表的桶数，表里的格子，标准库管它叫桶，个数问 `bucket_count()`。

桶数不随便挑。实验一的后半段，咱们往 `std::unordered_map<int, int>` 里按 1、2、3、5、8、13、21、34、55、89 个元素的节奏插值，每插一批打印一次 `bucket_count()`。13 个桶撑到 13 个元素，到 21 个元素时换成 29，再往后是 59、127。13、29、59、127 全是质数，相邻两次大约翻倍。咱们要说明，质数桶数是 libstdc++ 默认策略下的选择，标准没有规定桶数怎么取，别的标准库实现另有策略。

## 好的哈希函数让 key 散开

为什么偏爱质数，光讲道理说服力不够，咱们造一批有规律的 key 实测给您看。

```terminal
$ ./primer_09_hash_fn 2
1000 keys (0,100,200,...):
mod 100 : keys landing at index 0 = 1000
mod 101 : keys landing at index 0 = 10  distinct indices used = 101
```

咱们造了一千个 key，从 0、100、200 一直排到 99900，个个都是 100 的倍数。对 100 取模，一千个全部落进下标 0，别的 99 个下标一个都没分到。您把模数换成质数 101 再跑一遍，落到下标 0 的只剩 10 个，程序统计出 101 个下标个个有 key。道理摆在乘法里，随便挑一个 key 都是 100 的整数倍，比如 700 乘 100，对 100 取模全得 0，而 100 和 101 互质，key 里的倍数规律进不了余数。

![对合数取模全扎堆，对质数取模散开](./asset/09-hash-function/mod-prime-spread.drawio)

咱们把好哈希函数的标准从实验里收拢出来。散得开，key 的规律再明显，压进格子后也要尽量各归各格。算得快，查询每次都要过它一遍，它慢一点，整张表的查询跟着慢。整数恒等映射算得极快，散不散交给表挑质数模数去兜底，字符串没有现成的整数，就得真混合，往下看。

<StructureTrace kind="modulo" />

## 字符串怎么办：手写一个 FNV-1a

libstdc++ 给字符串准备的哈希在头文件里只留了个接口。`functional_hash.h` 第 213 到 218 行的 `_Hash_impl::hash` 拿默认种子 `0xc70f6907` 调 `_Hash_bytes`，声明在 `bits/hash_bytes.h` 第 49 行，函数体藏在库的二进制里，它具体用的算法咱们不猜。有意思的是同文件第 231 到 238 行还有一个 `_Fnv_hash_impl`，注释写明 similar to FNV-1a，默认种子 2166136261，逐字节异或再乘质数的写法在实现里确实有一席之地。

FNV-1a 本身短得出奇 <RefLink :id="2" preview="Landon Curt Noll, FNV 页面" />。IETF 草案 draft-eastlake-fnv 给出的流程是拿 offset_basis 当初值，每个字节异或进哈希，再乘 FNV_Prime，32 位版本的基数是 2166136261，质数是 16777619 <RefLink :id="3" preview="IETF, draft-eastlake-fnv-21, 2024" />。咱们照它写，十来行够了：

```cpp
// 32 位 FNV-1a，常数出自 IETF draft-eastlake-fnv
std::uint32_t fnv1a_32(const std::string& s) {
    std::uint32_t hash = 2166136261u;  // offset_basis
    for (unsigned char c : s) {
        hash ^= c;
        hash *= 16777619u;  // FNV_Prime
    }
    return hash;
}
```

```terminal
$ ./primer_09_hash_fn 3
== FNV-1a (32 bit) ==
fnv1a("a") = 3826002220  % 7 = 5
fnv1a("b") = 3876335077  % 7 = 6
fnv1a("hello") = 1335831723  % 7 = 2
fnv1a("olleh") = 2266170555  % 7 = 5
```

同一批字符串，FNV-1a 给出的值和 `std::hash` 给出的值对不上，“a” 在 `std::hash` 下是 4993892634952068459，在 FNV-1a 下是 3826002220，正常，标准本来就允许各家不同。两边对 7 取模都得到合法下标，具体落在哪格无所谓，散开就行。所以您也别想把哈希值跨编译器、跨进程复用，换一套算法也完全合规。密码学哈希是另一个话题，追求的性质和这里要的散开、快速不是一回事，本篇点到为止。

## 两个 key 挤进同一个格子怎么办

实验二已经给出了证据，对 101 取模还有 10 个 key 落在同一个下标里，格子就那么多，挤是躲不掉的常态。冲突的处理办法有两套路数，咱们在 [冲突：链地址与开放寻址](10-hash-collision.md) 展开，装填因子和扩容的节奏是它的下一篇 [装填因子与 rehash](11-load-factor-and-rehash.md) 的事。

上一篇 [deque 的分块](08-deque-blocks.md) 讲的是两步算术定位的下标查找，没读过的您可以回头翻一翻。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::hash"
    publisher="cppreference.com"
    chapter="特化清单，Notes 里哈希函数只需在同一次程序执行内对相同输入给出相同结果、部分实现用恒等哈希、非密码学用途的说明"
    url="https://en.cppreference.com/w/cpp/utility/hash"
  />
  <ReferenceItem
    :id="2"
    author="Landon Curt Noll"
    title="FNV Hash"
    publisher="isthe.com"
    url="https://www.isthe.com/chongo/tech/comp/fnv/"
  />
  <ReferenceItem
    :id="3"
    author="IETF"
    title="draft-eastlake-fnv-21, The FNV Non-Cryptographic Hash Algorithm"
    publisher="IETF"
    :year="2024"
    chapter="Internet-Draft，2024 年 1 月 7 日，FNV-1a 伪代码，32 位 offset_basis 2166136261（0x811C9DC5）与 FNV_Prime 16777619（0x01000193）"
    url="https://www.ietf.org/archive/id/draft-eastlake-fnv-21.txt"
  />
</ReferenceCard>
