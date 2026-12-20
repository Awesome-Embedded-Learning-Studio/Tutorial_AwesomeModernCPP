---
title: "通用哈希与哈希 DoS"
description: "数据结构 primer 第二十五篇。哈希表平均 O(1) 的前提是哈希函数把 key 撒得开，确定性哈希一旦公开，攻击者可以离线造出一批落进同一个桶的 key，把平均情形拖成最坏情形。通用哈希族 h_{a,b}(x) = ((ax+b) mod p) mod m 的冲突概率至多 1/m，穷举实验里 p=1009、m=101 给出 0.00892，低于 0.00990，另一半实验对比了弱哈希与 FNV-1a 在链式表里的比较次数。"
chapter: 7
order: 25
tags:
  - host
  - cpp-modern
  - 容器
  - 基础
  - 入门
  - beginner
difficulty: beginner
platform: host
reading_time_minutes: 9
prerequisites:
  - "冲突：链地址与开放寻址"
  - "装填因子与 rehash"
related:
  - "Cuckoo 哈希"
  - "Python 字典为什么变小了"
cpp_standard: [11]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 通用哈希与哈希 DoS

[冲突：链地址与开放寻址](10-hash-collision.md)和[装填因子与 rehash](11-load-factor-and-rehash.md)讲哈希表时，咱们拿平均情形说话：key 均匀撒进桶里，每条链的平均长度是常数，一次查找走常数步。前提藏在哈希函数里，它得把输入撒得开。您今天能用上这个平均值，靠的是一个没被说出口的假设，输入不是冲着你选定的哈希函数特意造出来的。这一篇把假设摆到桌面上，再看有人故意违反它时会发生什么。

## 确定性哈希的软肋

多数语言给字符串用的哈希函数是固定算法，源码公开，谁都能拿它算任意 key 的桶号。攻击者拿到你程序里的哈希函数，离线造出一批互相冲突的 key，再把这些 key 当作普通输入送进来。守方这边每条链的平均长度原本是一两节，现在全挤进同一个桶，查找从常数步退化成走完整条链。一批 key 插进去的代价从线性涨到平方，请求一多，CPU 就耗在走链上。

咱们拿链式表量一遍，实验里把哈希函数换成两种。弱哈希只看字符串长度，构造起来最省事，把 key 补齐成同样长度就能让它们全落到一个桶。好哈希用 FNV-1a 混一遍字节，同样的 key 撒进 4096 个桶。插入时每遇到一条已有链，就按链上的节点逐个比较，比较次数能直接量出平均情形被破坏到什么程度：

```terminal
$ g++ -std=c++23 -O2 code/examples/vol3/primer_25_universal_hash.cpp -o /tmp/primer_25_universal_hash && /tmp/primer_25_universal_hash
== 实验一：通用哈希族的同桶概率 ==
  x=1 y=2 同桶 9072/1017072 = 0.00892，1/m = 0.00990
  x=17 y=901 同桶 9072/1017072 = 0.00892，1/m = 0.00990
  x=0 y=1008 同桶 9072/1017072 = 0.00892，1/m = 0.00990

== 实验二：弱哈希与好哈希的链式查找 ==
  n= 2000 弱哈希(按长度)：比较 1999000 次
  n= 2000 好哈希(FNV-1a)：比较 550 次
  n= 4000 弱哈希(按长度)：比较 7998000 次
  n= 4000 好哈希(FNV-1a)：比较 1990 次
  n= 8000 弱哈希(按长度)：比较 31996000 次
  n= 8000 好哈希(FNV-1a)：比较 6912 次
```

咱们念实验二。弱哈希三行的比较次数分别是 n(n−1)/2，n=8000 时是 31996000 次，整条链走到底才查完。好哈希那三行随 n 只涨了几千次，3000 多个节点分到 4096 个桶，平均每条链不到一个节点。两边的插入顺序完全一样，差别只在哈希函数输出落到了哪些桶。攻击者要做的事，就是对着咱们程序里用的哈希函数离线搜出一批落进同一个桶的输入，再由网络请求送进来。

<StructureTrace kind="chains" />

## Carter 与 Wegman 的通用哈希族

咱们能不能换一组哈希函数，让攻击者不管怎么挑输入，都保证不了冲突比例？Carter 与 Wegman 在 1979 年发表了论文，题为 Universal Classes of Hash Functions <RefLink :id="1" preview="Carter, Wegman, Universal Classes of Hash Functions, 1979" />，里面给了构造。取一个比 key 取值范围大的素数 p，再取一个桶数 m，咱们从下面这组函数里随机挑一个：

```text
h_{a,b}(x) = ((a * x + b) mod p) mod m，a 从 1 到 p-1，b 从 0 到 p-1
```

对任意一对不同的 key x 与 y，随机挑选 a、b 之后，h(x) 等于 h(y) 的概率不超过 1/m。这个性质叫通用性，意思是冲突概率有上界，不依赖攻击者选了哪些 key。咱们在实验一里把 p 取 1009、m 取 101，把 a、b 的所有组合穷举一遍。x 与 y 落在同一个桶的比例是 0.00892，比 1/m 的 0.00990 还低一点。三组不同的 x、y 给出同一个结果，因为比例只跟 p、m 和这对 key 是否相等有关。

把哈希族和随机化接到一起，哈希表就有了一个可证明的平均情形。攻击者看不到你这次运行随机选中的 a、b，他离线算出的那一批 key 落到桶里的分布跟随机输入没有区别。代价是每次进程启动要重新挑一次参数，表里 key 的桶号也会随这次运行变化，序列化或跨进程共享桶号就不成立了。

## 从算法复杂度到拒绝服务

Crosby 与 Wallach 在 2003 年 USENIX Security 上报的算法复杂度攻击 <RefLink :id="2" preview="Crosby, Wallach, Denial of Service via Algorithmic Complexity Attacks, 2003" />，咱们看看它怎样把理论差别变成低带宽的拒绝服务手段。攻击者不需要打满带宽，只要让服务端把 CPU 耗在哈希表的冲突链上。论文摘要里写得很直白，这类攻击利用的是算法在平均情形与最坏情形之间的差距，并且现代通用哈希技术能在性能上与常见哈希函数相比，同时对这类攻击有可证明的防护。

工业界的回应落在随机化上。Python 从 3.4 起按 PEP 456 <RefLink :id="3" preview="Python Software Foundation, PEP 456" /> 把字符串与字节串的默认哈希换成 SipHash，哈希带一个随机种子，种子可以通过环境变量 `PYTHONHASHSEED` <RefLink :id="4" preview="Python Software Foundation, PYTHONHASHSEED" /> 指定或禁用。SipHash 由 Aumasson 与 Bernstein 在 2012 年提出 <RefLink :id="5" preview="Aumasson, Bernstein, SipHash: a fast short-input PRF, 2012" />，目标场景里写明了网络流量认证和防哈希洪水攻击的哈希表查找，短输入上比基于通用哈希的 MAC 更快。咱们用带密钥的哈希时，密钥要保密，密钥漏出去，随机性也就跟着漏出去。

随机化的边界也要说清。它让攻击者猜不到这次运行的桶分布，相当于把作恶成本抬到“每次重新算”的程度，并没有让冲突本身消失。咱们程序里要处理的对手若可以反复探测响应时间，或者哈希参数会公开，就该换成密码学哈希并以固定密钥保护。通用哈希族负责给出概率界的证明，带密钥的哈希负责实际使用，两件事配合着来。

## 下一篇接什么

哈希的冲突概率有了保证，哈希表本身的装填上限还在那里。开放寻址表一旦装满，落单的 key 需要另找位置，挪动又可能引发新的冲突。下一篇 [Cuckoo 哈希](26-cuckoo-hashing.md)，咱们看每个 key 拿两个候选位置时，插入怎样通过踢人把表填得更满，查找又怎样只查两个位置。

<OnlineCompilerDemo
  title="通用哈希族同桶概率与弱哈希链式查找对比"
  source-path="code/examples/vol3/primer_25_universal_hash.cpp"
  description="第一段穷举通用哈希族在 p=1009、m=101 上的全部参数，量落在同一个桶的比例。第二段用同一批补齐长度的 key 比较弱哈希与 FNV-1a 的链式比较次数。"
  allow-run
/>

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="Carter, Wegman"
    title="Universal Classes of Hash Functions"
    publisher="Journal of Computer and System Sciences"
    :year="1979"
    chapter="18(2):143–154"
    url="https://doi.org/10.1016/0022-0000(79)90044-8"
  />
  <ReferenceItem
    :id="2"
    author="Crosby, Wallach"
    title="Denial of Service via Algorithmic Complexity Attacks"
    publisher="USENIX Security"
    :year="2003"
    url="https://www.usenix.org/legacy/events/sec03/tech/full_papers/crosby/crosby.pdf"
  />
  <ReferenceItem
    :id="3"
    author="Python Software Foundation"
    title="PEP 456：Secure and interchangeable hash algorithm"
    publisher="Python Software Foundation"
    url="https://peps.python.org/pep-0456/"
  />
  <ReferenceItem
    :id="4"
    author="Python Software Foundation"
    title="PYTHONHASHSEED"
    publisher="Python Software Foundation"
    url="https://docs.python.org/3/using/cmdline.html#envvar-PYTHONHASHSEED"
  />
  <ReferenceItem
    :id="5"
    author="Aumasson, Bernstein"
    title="SipHash: a fast short-input PRF"
    publisher="ePrint 2012/351"
    :year="2012"
    url="https://eprint.iacr.org/2012/351"
  />
</ReferenceCard>
