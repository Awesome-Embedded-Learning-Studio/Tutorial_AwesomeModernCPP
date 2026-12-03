# 卷七第 4 章 覆盖率与嵌入式测试配套示例

一个 `clamp` / `sum_range` 的小库和两批测试。第一批只测了 `clamp` 的下界，覆盖率报告里 `return high` 和整个 `sum_range` 都是未执行；第二批补两条测试，行覆盖到 100%。正文用这两份 gcov 报告讲「量—补—再量」。

## 构建与运行

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS=--coverage
cmake --build build -j
ctest --test-dir build
gcov -o build/CMakeFiles/calc.dir build/CMakeFiles/calc.dir/calc.cpp.gcda
```

`--coverage` 让编译器顺带产出 `.gcno`（结构）和 `.gcda`（运行计数），`gcov` 读这两份文件出报告。

## 看什么

- 第一批测试跑完后 `calc.cpp.gcov` 里 `return high` 和 `sum_range` 的函数体是 `#####`：从未执行。
- `test_calc_extra.cpp` 补上界分支和 `sum_range` 各一条测试，再跑 gcov，`Lines executed` 从 45.45% 到 100%。`arm/main.cpp` 里 `clamp` 调两次、`sum_range` 调一次。

## arm/：交叉覆盖

`arm/main.cpp` 是给交叉编译用的小入口，调用 `clamp` 两次、`sum_range` 一次。正文演示用 ARM 工具链带 `--coverage` 编译、在 qemu-user 里跑、再用目标工具链自带的 gcov 读计数，命令都在正文里。
