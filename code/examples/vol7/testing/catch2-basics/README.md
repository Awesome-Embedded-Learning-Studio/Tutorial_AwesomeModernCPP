# 卷七第 4 章 Catch2 入门配套示例

一个 `add` / `join` 的小库，加一组演示 Catch2 基本写法的测试：`TEST_CASE`、`REQUIRE` / `CHECK`、`SECTION`、标签、`Approx`。

## 构建与运行

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

直接跑测试程序可以看 Catch2 自己的输出：

```sh
./build/tests --list-tests
./build/tests -s
./build/tests "[add]"
```

`-s` 让成功的断言也打出来。`[add]` 是按标签筛选用例。

## 看什么

- `vector sizing` 用例里有两个 `SECTION`。`-s` 的输出里，这个用例会从开头跑两遍，`REQUIRE(v.size() == 3)` 跟着出现两次。
- `ctest` 把每个 `TEST_CASE` 注册成一个测试，`SECTION` 不单独注册。
- 把某个 `CHECK` 改成故意失败，再直接跑测试程序，看它继续跑后面的断言；把 `CHECK` 换成 `REQUIRE`，失败后当前用例就停下。
