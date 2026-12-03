# 卷七第 4 章 Catch2 高级技巧配套示例

同一个 `add` / `join` 小库，六个用例演示 Catch2 的四样进阶写法：matcher、生成器、fixture、BDD 宏。

## 构建与运行

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

直接跑测试程序：

```sh
./build/tests --list-tests
./build/tests -s
./build/tests "[generators]"
```

## 看什么

- `string matchers` 与 `float matchers` 用 `REQUIRE_THAT`，失败时 Catch2 会把 matcher 的描述和实际值一起打出来。
- `generator over values` 的 `GENERATE(1, 2, 3)` 让这个用例跑三遍；`generator with section` 的两个生成值各跑一遍 `SECTION`。
- `fixture keeps state` 用 `TEST_CASE_METHOD`，每个 partial run 拿到一个新的 fixture 实例。
- `Scenario: join builds a sentence` 是 BDD 写法，`SCENARIO` 注册的用例名会被加上 `Scenario:` 前缀。
- `ctest` 里是 6 条测试，生成器不会把用例拆成多条；断言数是 10 条。
