# 卷七第 4 章 Mock 与测试隔离配套示例

一个 `Report` 依赖 `Clock` 接口。示例给同一份被测代码配两套测试：GoogleTest + gMock 的 mock，和 Catch2 的手写 fake。

## 构建与运行

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

直接跑两个测试程序：

```sh
./build/gmock_tests
./build/catch2_tests
```

## 看什么

- `clock.h` 把时间来源抽成一个纯虚接口 `Clock`，`report.h` 的构造函数收一个 `const Clock&`。被测代码不知道真实时间从哪来。
- `gmock_tests.cpp` 用 `MOCK_METHOD` 造 `MockClock`，`EXPECT_CALL(clock, now()).WillOnce(Return(42))` 规定调用和返回值；`Report::stamp()` 拿到的是 `"at 42"`。
- `catch2_tests.cpp` 手写 `FixedClock`，同样返回 42，用 `REQUIRE` 检查结果。
- 把 `EXPECT_CALL` 的次数改成两次、只调用一次，看 gMock 的失败信息：`Expected: to be called twice`、`Actual: called once`。
