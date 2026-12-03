# 卷七第 4 章 测试框架选型配套示例：同一个计算库，三套测试

三个子目录各是一个独立 CMake 工程，做同一件事：给一个 `add` / `join` 的小库写三个测试，分别用 GoogleTest、Catch2、doctest。三个工程都用 FetchContent 拉取框架，版本钉在：

- GoogleTest `v1.18.0`
- Catch2 `v3.16.1`
- doctest `v2.5.3`

第一次配置会克隆框架源码，耗时不代表代码本身；第二次配置和增量构建快得多。

## 构建与运行

```sh
cd gtest        # 或 catch2、doctest
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

三个工程都能被 `ctest` 按测试名发现：GoogleTest 用 `gtest_discover_tests`，Catch2 用 `catch_discover_tests`，doctest 用 `doctest_discover_tests`。

## 看什么

- 三份 `test_add.cpp` 的写法差异：`TEST` 对 `TEST_CASE`、`EXPECT_EQ` 对 `REQUIRE`/`CHECK`。
- 三份 `CMakeLists.txt` 接入框架的部分：FetchContent 声明、链接的 target、注册测试的函数。
- 故意改错一个期望值再跑，对照 `ctest` 之外的直接输出：三个框架的失败信息各长什么样，正文有实拍。
