---
title: "缓存命中了，为什么还在加载数据:try_emplace 的第二个参数"
description: "用 unordered_map 做缓存，try_emplace(key, load(key)) 看着像不在才加载，可 load(key) 是函数实参，进入函数之前就已经求值，命中与否每次都跑。键空间 100、访问 10000 次，命中率从 0% 到 99% 加载次数都是 10000，换成 find 之后才加载的写法，加载次数等于条目数。耗时几乎没变，因为这个 load 太便宜，调用次数和耗时要分开记录。标准 expr.call 注明实参求值的副作用排在进入函数之前。原来的写法在第二个参数不贵的时候仍然值得用。"
chapter: 16
order: 1
difficulty: intermediate
platform: host
reading_time_minutes: 8
tags:
  - host
  - cpp-modern
  - intermediate
  - unordered_map
  - 容器
  - 优化
prerequisites:
  - "卷一·ch04: 指针基础"
related:
  - "循环还没走完，脚下的数组换了地方:范围 for 里 push_back"
cpp_standard: [11, 17]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 缓存命中了，为什么还在加载数据:try_emplace 的第二个参数

这一篇是 Ineffective C++ 的第一案，写给在项目里用过 `std::unordered_map` 做缓存的您。您手边有 g++ 或者 clang++ 就够了，GDB 是用不上的。读完这篇您就能说清 `try_emplace` 的第二个参数什么时候被求值，知道为什么它看着像是只在缺失时加载的写法，却每次都加载了，也知道判断该放在什么地方。

## 一段看起来很合理的缓存

咱们要看的这段代码，写它的人要的东西是一个缓存:键在就用缓存里的值，键不在的就去加载一次再存进去。`try_emplace` 的文档说它只在键不存在时才插入，听起来正好是对得上的，于是有了下面这一行。配套代码放在了 `code/volumn_codes/ineffective-cpp/01-try-emplace/`，`ineffective.cpp` 的核心就是它:

```cpp
std::unordered_map<int, int> cache;
long loads = 0;
auto load = [&](int key) {
    ++loads;
    return key * 2;  // 真实项目里这里可能是读文件、查数据库
};

cache.try_emplace(key, load(key));  // 看着像"不在才加载"，实际每次都调 load
```

咱们贴的片段是节选，源码里从 `cache` 的声明到调用行之间还隔着冷键的声明(冷键就是从没被访问过、肯定不在缓存里的键)、计时起点、`for` 循环头和取键的那一行，调用行后面还有循环的闭括号和计时终点，这些咱们都去掉了，贴出来的代码缩进也按片段重排过。

咱们把键空间固定成 100 个，访问的次数是 10000，用 `load` 里的一个计数器数它被调了多少回，命中率咱们挑了 0%、50%、90%、99% 四档各跑一遍。编译选项咱们选了 `-O2`，编译器挑了 g++ 16.2.1，计数是不受机器快慢影响的:

```text
命中率   ineffective: try_emplace(key, load(key))   fixed: find 之后才 load
0%       entries=10000 loads=10000                  entries=10000 loads=10000
50%      entries= 5050 loads=10000                  entries= 5050 loads= 5050
90%      entries= 1090 loads=10000                  entries= 1090 loads= 1090
99%      entries=  199 loads=10000                  entries=  199 loads=  199
```

咱们看 `loads` 那一列。左边的加载次数在每一档命中率下都是 10000，和访问次数是一样多的，命中率 99% 的时候缓存里明明只有 199 个条目，加载的次数却也到了 10000 回。右边的数字才是写代码的人想要的，加载次数等于条目数的，每个键只加载了一次。

## 第二个参数是在调用之前求值的

`try_emplace` 的插入语义没有骗人，键已经在缓存里的时候，它确实什么都没插。问题出在 `load(key)` 这个表达式的身上，它是一个函数调用的实参。咱们回到 C++ 对函数参数的规定。参数在控制权进入函数之前就已经求值完毕了，这是标准写明的，出处在草案的 `[expr.call]`，`[expr.call]` 管的就是函数调用表达式。标准在那里附了一句注释，写的是实参求值的全部副作用都排在进入函数之前，咱们照着注释往下推，`try_emplace` 哪怕最后决定了不插入，`load(key)` 也早就跑过了。文档里说的不存在才插入，只管插入这一步的事，参数什么时候算，它是管不着的。咱们看一眼它在标准里的签名:

```cpp
template <class... Args>
pair<iterator, bool> try_emplace(const key_type& k, Args&&... args);
```

`args` 是要转发给 `mapped_type` 构造函数的参数，咱们可以把 `mapped_type` 理解成 `unordered_map` 里值那一半的类型，本篇用的就是 `int`，`load(key)` 的返回值在这里被当成构造 `int` 的参数传了进去。咱们再读一遍这一行的实际顺序:头一步把 `load(key)` 算出来，然后才去查键的，键不在就用刚算出来的值构造，键在就把刚算出来的值扔掉。命中率越高的时候，扔掉的值也就越多了。

## 耗时几乎没变

咱们也量了耗时，90% 命中那一档的两个版本各跑了五次，都在 0.06 毫秒上下的样子，差别是淹没在波动里的:

```text
ineffective / fixed (ms)
0.073 / 0.063
0.058 / 0.061
0.059 / 0.059
0.060 / 0.060
0.058 / 0.059
```

原因是这个 `load` 太便宜了，它干的只是一次乘法加一次自增，咱们推断它的代价和哈希表查询是一个量级的，证据里咱们没有单独给它计过时。调用次数减少了多少和耗时缩短了多少，这两样咱们要分开记录，这一篇就是现成的例子:加载次数从 10000 降到了 1090，耗时却几乎是没变的，咱们五次量下来两个版本都在 0.06 毫秒上下，`fixed` 那一版有时候还略慢了一点。真把 `load` 换成一次真实的 IO，也就是读一个文件或者查一次数据库的活，单次代价就从纳秒变成了毫秒。到那时候加载的次数就等于耗时了，8910 次多余的加载也就成了 8910 次多余的 IO。这个数字咱们没有模拟，您的 `load` 有多贵，差距也就会有多大了。

## 把判断放到调用之前

修法的思路其实只有一条，把要不要加载的判断放到调用之前。咱们看配套的 `fixed.cpp` 用的是 `find`，它查到了就直接返回，查不到咱们才用 `emplace` 去插入。`emplace` 和 `try_emplace` 都是原地插入，区别咱们可以这么记:`try_emplace` 保证键在了就既不构造值也不碰实参，`emplace` 咱们就不能指望它不碰实参，它的参数照样会在调用前算一遍。

```cpp
template <class Map, class Key, class F>
typename Map::mapped_type& get_or_load_find(Map& map, const Key& key, F&& load) {
    auto it = map.find(key);
    if (it == map.end()) it = map.emplace(key, load(key)).first;
    return it->second;
}
```

咱们查到了就直接返回引用，没查到的时候才去调用 `load`。代价是缺失的时候要查两回哈希表，`find` 查的那一回之外还要再来一回 `emplace`，可缺失的情况本来就是少数的，而且 `load` 的代价通常远大于一次哈希查询。`operator[]` 是不能拿来干这件事的，键不存在的时候它会默认构造一个值出来，随后还得再覆盖一次的，而且想区分缓存里存的是默认值和键根本不存在的情况，就难了。

## 原来的写法什么时候还能用

咱们把 `load(key)` 限定成一个纯计算，它的代价和哈希查询是一个量级的，那原来的写法就没有做多余的功，`try_emplace` 的一行也比 `find` 加 `emplace` 的两行短。还有一种情况咱们也放行:参数本来就是要算的，比如 `cache.try_emplace(key, key * 2)` 里的值是从键直接推出来的，算它本身是没有额外代价的，那时候 `try_emplace` 仍然是顺手的。您要判断的只有一件，第二个参数的求值到底贵不贵，贵的话就把判断放到前面。

配套代码放在了 `code/volumn_codes/ineffective-cpp/01-try-emplace/`，`ineffective` 和 `fixed` 两个程序收的都是同一个参数，您构建好以后就把 0、50、90、99 这几档命中率各跑一遍，您对着 `loads` 那个数看。

## 参考

- [C++ 标准草案的 `[expr.call]`](https://eel.is/c++draft/expr.call)
- [cppreference: std::unordered_map::try_emplace](https://en.cppreference.com/w/cpp/container/unordered_map/try_emplace)
