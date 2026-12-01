# 卷七第 3 章 性能分析配套示例：先量，再改

两个程序做同一件事：把一百万个字符拼进字符串，重复 200 轮，最后累加长度。`fast.cpp` 只多了一行 `reserve`。用 `-O2 -g` 编译，命令在下面。

## 编译

```sh
g++ -std=c++20 -O2 -g slow.cpp -o slow
g++ -std=c++20 -O2 -g fast.cpp -o fast
```

## 计时：先看差多少

```sh
time ./slow
time ./fast
```

`slow` 的 `sys` 时间明显，`fast` 的 `sys` 接近零。差别不在算法，在反复扩容。

## perf stat：看计数器

```sh
perf stat ./slow
perf stat ./fast
```

关注 `page-faults`、`instructions`、`cpu-cycles` 三行。

## perf record：采样找热点

```sh
perf record -o slow.data ./slow
perf report --stdio -i slow.data --no-children --sort symbol --percent-limit 1
```

## callgrind：数指令

```sh
valgrind --tool=callgrind --callgrind-out-file=slow.callgrind ./slow
callgrind_annotate --auto=yes --threshold=95 slow.callgrind | head -30
```

## gprof：`-pg` 编译

```sh
g++ -std=c++20 -O2 -g -pg slow.cpp -o slow-pg
./slow-pg
gprof ./slow-pg gmon.out | head -40
```

完整会话与解释见文章正文。工具版本以本机为准：GCC 16.2.1、perf 7.3.1-1、Valgrind 3.25.1、gprof 2.47、WSL2 内核 6.18.33.2。
