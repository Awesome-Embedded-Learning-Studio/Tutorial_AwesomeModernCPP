---
chapter: 7
cpp_standard:
- 11
- 14
- 17
- 26
description: Semantics, usage, and best practices for C++11-17 standard attributes, plus the _ placeholder variable in C++26
difficulty: intermediate
order: 1
platform: host
prerequisites:
- 'Deep Dive into RAII: The Cornerstone of Resource Management'
reading_time_minutes: 12
related:
- 'C++20-23 New Attributes: Performance-Oriented Compiler Hints'
tags:
- host
- cpp-modern
- intermediate
title: 'Deep Dive into Standard Attributes: Making the Compiler Your Code Reviewer'
translation:
  source: documents/vol2-modern-features/ch07-attributes/01-standard-attributes.md
  source_hash: 2841d1df9d06e1b4f90380deb8c8ab7f4577e5efed35f85cdd302f1066962bfb
  translated_at: '2026-12-29T06:36:31+00:00'
  engine: anthropic
  token_count: 4237
---
# Deep Dive into Standard Attributes: Making the Compiler Your Code Reviewer

When we write code, a few situations keep coming up that make our heads hurt: we call a function that returns an error code, forget to check it, and the compiler waves it through without a peep; a parameter goes unused under one build configuration, and the compiler floods the screen with unused-variable warnings; we want to flag an API as obsolete, but documentation or comments are the only way to remind callers. The standard attribute syntax `[[attribute]]`, introduced in C++11 and extended step by step in later versions, exists to solve exactly these problems—a standardized way to pass extra information to the compiler and let it run static checks for us.

> One-sentence summary: **Attributes are declarative hints to the compiler. They do not change program semantics, but they help the compiler catch errors or generate better code.**

The four attributes this article focuses on fall into two camps: the first two leave the compiler dead silent when you omit them and start warning the moment you write them; the other two, when omitted, pester you with false-positive warnings, and writing them restores the quiet:

![Comparison of the four standard attributes' effects](./01-standard-attributes-effects.drawio)

------

## Basic Syntax of Attributes

C++ standard attributes use double square brackets `[[attr]]`. Multiple attributes can be written together `[[attr1, attr2]]` or separately `[[attr1]] [[attr2]]`—the effect is the same. Attributes can sit in many positions—function declarations, variable declarations, class declarations, enum declarations, the case statements of a switch, and so on—depending on the kind of attribute.

> **Verification**: Compilation tests show that `[[attr1, attr2]]` and `[[attr1]] [[attr2]]` produce exactly the same warnings, and attribute order has no effect either.

Before attributes were standardized, every compiler had its own syntax: GCC/Clang used `__attribute__((xxx))`, MSVC used `__declspec(xxx)`. The advantage of standard attributes is portability—every conforming compiler must support them. The standard also reserves a namespace-prefix mechanism, though, such as `[[gnu::always_inline]]` or `[[clang::fallthrough]]`, so compiler extensions can be expressed in the same unified syntax.

> **Attributes by version**: C++11 introduced `[[noreturn]]` and `[[carries_dependency]]`; C++14 introduced `[[deprecated]]`; C++17 introduced `[[nodiscard]]`, `[[maybe_unused]]`, and `[[fallthrough]]`. Different attributes were standardized in different versions, so pay attention to your target compiler's support when using them.

```cpp
// 单个属性
[[nodiscard]] int check_status();

// 多个属性
[[nodiscard, deprecated("Use new_version()")]]
int old_function();

// 编译器扩展属性
[[gnu::always_inline]] inline void hot_path();
[[gnu::format(printf, 1, 2)]] void log_msg(const char* fmt, ...);
```

------

## [[nodiscard]]: Warn When the Return Value Is Ignored

This is arguably the most practically valuable attribute in systems programming. It tells the compiler: if the caller ignores this function's return value, issue a warning.

### Basic Usage

```cpp
[[nodiscard]] ErrorCode initialize_hardware() {
    if (!check_power_supply()) return ErrorCode::PowerFailure;
    if (!setup_clocks())       return ErrorCode::ClockError;
    return ErrorCode::Ok;
}

// 不检查返回值——编译器发出警告
initialize_hardware();

// 正确用法
if (initialize_hardware() != ErrorCode::Ok) {
    handle_error();
}
```

In systems development, hardware initialization, sensor reads, and communication operations can all fail. Ignoring a return value means you may keep running while the system is already in a broken state, and the consequences are hard to predict. `[[nodiscard]]` turns "should have checked but forgot" into a compiler warning instead of a runtime bug that only surfaces after deployment.

### The C++20 Enhancement: Custom Messages

C++20 lets you attach a custom message to `[[nodiscard]]`, so the compiler can show a more specific explanation when it issues the warning:

```cpp
[[nodiscard("Must check: hardware initialization may fail")]]
ErrorCode init_board();
```

If a caller writes `init_board();` without checking the return value, the compiler displays your message instead of a generic "ignoring return value" warning.

### Applying It to Types

`[[nodiscard]]` can also be placed on the definition of a class or enumeration. Every function returning that type then automatically carries nodiscard semantics:

```cpp
enum class [[nodiscard]] ErrorCode {
    Ok,
    InvalidParam,
    Timeout,
    HardwareError
};

// 任何返回 ErrorCode 的函数都会自动触发检查
ErrorCode read_sensor(uint8_t id);
read_sensor(5);  // 警告：忽略了返回值
```

### nodiscard Is Not Mandatory

Note that `[[nodiscard]]` only produces a warning, not an error. A caller can still bypass it with an explicit cast:

```cpp
(void)init_board();             // 显式转换，消除警告
static_cast<void>(init_board()); // 同上
```

This means your team's coding standard may need to ban this pattern. `[[nodiscard]]` says "please check," not "must check"—but that is already far better than nothing.

------

## [[maybe_unused]]: Silencing "Unused" Warnings

This attribute tells the compiler: this variable or parameter may go unused, so please don't warn about it.

### Conditional Compilation Scenarios

The most common use is conditional compilation. A parameter is used in one configuration and unused in another:

```cpp
void sensor_task([[maybe_unused]] void* param) {
#ifdef USE_RTOS
    // RTOS 模式下使用 param
    auto* config = static_cast<TaskConfig*>(param);
    configure_sensor(config->port);
#else
    // 裸机模式下不用 param
    configure_sensor(kDefaultPort);
#endif
}
```

Without `[[maybe_unused]]`, a bare-metal build makes the compiler warn that `param` is unused. The old approaches were to write `(void)param;` in the function body, or to comment out the parameter name: `void* /*param*/`. `[[maybe_unused]]` is more semantic than `(void)` and less error-prone than commenting out parameter names.

### Unused Members in Structured Bindings

When you need only some members of a structured binding, the rest can be marked `[[maybe_unused]]`. The more common practice, though, is to use an underscore `_` as an "I don't care about this" placeholder. Before C++26, that was just a convention. `_` was an ordinary variable name, and declaring it twice in the same scope gave you a redefinition error. P2169 made `_` a placeholder variable in C++26. Here's what we can do with it:

```cpp
std::map<int, std::string> cache;

for (const auto& [_, value] : cache) {   // We only need value
    // ...
}

// We can declare _ more than once in the same scope, without inventing names like _1 and _2
auto _ = lock_a.try_lock();
auto _ = lock_b.try_lock();

// We can even use _ twice in one structured binding
auto [_, middle, _] = std::tuple{1, 2, 3};
```

We tested two edge cases. If we declare `_` just once, we can still read it like any other variable. It hasn't become invisible. But if we declare it twice in the same scope and then try to read it, GCC reports `reference to '_' is ambiguous` and Clang reports `ambiguous reference to placeholder '_', which is defined multiple times`. Neither compiler lets us read it.

Using `_` twice in a function parameter list is still a redefinition error, so `void f(int _, int _)` won't compile. The feature-test macro is `__cpp_placeholder_variables`, and both GCC 16.2.1 and Clang 23.1.5 report `202306`.

I'd heard that `_` could have a special meaning in the global namespace because POSIX's `<ctype.h>` once defined a global function named `_`. We included `<cctype>` and then wrote `auto _ = 1;`. Neither compiler reported a conflict. That's what we observed, though, not a guarantee from the standard, so keep an eye on this if you switch compilers.

### Comparison with the Traditional Approaches

The old ways of silencing unused warnings each had drawbacks: `(void)param` is a runtime no-op statement sitting in the code, looking like something was forgotten; commenting out the parameter name as `/*param*/` is easy to overlook updating when the parameter type changes; and the compiler-specific attribute `__attribute__((unused))` is not portable. `[[maybe_unused]]` is the standardized, semantically explicit solution.

Before C++26, the `_` placeholder from the previous section had a limitation of its own. It was an ordinary variable name, so the second time we needed it in the same scope, we had to pick a different name. P2169 removes that limitation. That's why it's only from C++26 onward that `_` earns a place alongside `[[maybe_unused]]`.

------

## [[deprecated]]: Marking Obsolete APIs

`[[deprecated]]` lets you mark obsolete functions, classes, or variables through compiler warnings. It has been supported since C++14, and it can carry a custom message explaining what to use instead.

### Basic Usage

```cpp
[[deprecated("Use new_handler() instead")]]
void old_handler();

// 调用 old_handler() 会产生编译警告，附带你写的消息
old_handler();
// warning: 'old_handler' is deprecated: Use new_handler() instead
```

### Application in Library Version Migration

During a library's version upgrades, `[[deprecated]]` is a very useful tool. You can mark old APIs as deprecated rather than deleting them outright, giving users time to migrate:

```cpp
class SensorManager {
public:
    // 旧 API——仍然可用，但标记为过时
    [[deprecated("Use read_sensor_data() which returns more information")]]
    bool read_sensor(uint8_t id, uint16_t* value);

    // 新 API
    SensorData read_sensor_data(uint8_t id);
};

// 枚举值也可以标记为 deprecated
enum class SensorType {
    Temperature,
    Humidity,
    [[deprecated("Use Pressure instead")]]
    Barometer,   // 旧名称
    Pressure      // 新名称
};
```

This "deprecate first, delete in the next major version" approach is far friendlier than removing an API outright. Callers see the warning at compile time and know they need to migrate.

### The Scope of deprecated

`[[deprecated]]` can be placed on almost any entity: functions, classes, enumerations, enumerator values, variables, template specializations, namespaces (since C++17), and so on. That means you can deprecate an entire class, not just a single function:

```cpp
[[deprecated("Use NewSensorManager instead")]]
class OldSensorManager { /* ... */ };
```

------

## [[fallthrough]]: Intentional Fallthrough in a switch

In a switch statement, when a case does not end with `break`, execution "falls through" to the next case. The compiler warns about this because it might be a forgotten `break`. But sometimes fallthrough is deliberate—`[[fallthrough]]` is how you tell the compiler "I did that on purpose, stop warning me."

### Basic Usage

```cpp
void handle_event(uint8_t event) {
    switch (event) {
        case 0x01:
            toggle_led(LED1);
            [[fallthrough]];  // 明确表示有意贯穿

        case 0x02:
            toggle_led(LED2);
            break;

        case 0x03:
            toggle_led(LED3);
            break;

        default:
            handle_unknown(event);
            break;
    }
}
```

`[[fallthrough]]` must be placed after the last statement of a case and before the next case label, and it must be followed by a semicolon. Put it anywhere else, and the compiler may ignore it or reject it.

### A Typical Scenario in State Machines

When implementing a state machine, if several states share some processing logic, fallthrough is a very natural choice:

```cpp
enum class State { Idle, Initializing, Running, Paused, Error };

void handle_state(State current, Event ev) {
    switch (current) {
        case State::Idle:
            if (ev == Event::Start) {
                current = State::Initializing;
            }
            [[fallthrough]];  // Idle 和 Initializing 共享初始化逻辑

        case State::Initializing:
            init_hardware();
            current = init_ok() ? State::Running : State::Error;
            break;

        case State::Running:
            run_task();
            break;

        case State::Paused:
        case State::Error:
            // 两个状态共享处理逻辑，直接贯穿
            recover();
            break;
    }
}
```

Notice the last part of the example: there is no `[[fallthrough]]` between `Paused` and `Error`—because there are no statements between them, and the compiler does not warn for empty cases.

------

## [[noreturn]]: Functions That Never Return

`[[noreturn]]` marks functions that never return to their caller. Such functions either call `std::terminate()` or `exit()`, enter an infinite loop, or throw an exception.

```cpp
[[noreturn]] void fatal_error(const char* msg) {
    std::fprintf(stderr, "FATAL: %s\n", msg);
    std::abort();
}

[[noreturn]] void hang_forever() {
    while (true) {
        // 嵌入式中的安全停机模式
    }
}

void check_critical(bool ok) {
    if (!ok) {
        fatal_error("Critical check failed");
        // 编译器知道这里不会返回，后续代码不可达
    }
    // 编译器可以优化此分支，不需要考虑 fatal_error 返回的情况
    proceed();
}
```

`[[noreturn]]`'s value to the compiler lies in optimization: the compiler knows no control flow comes back after `fatal_error()`, so it doesn't need to generate code for a return path. On top of that, the compiler can use it to eliminate "function might not return a value" warnings.

> **Optimization effect**: Assembly tests show that at the `-O2` optimization level, the compiler does optimize away the unreachable code after a call to a `[[noreturn]]` function. That said, modern compilers have strong static analysis; even without the `[[noreturn]]` hint, they can infer that a function never returns in some simple scenarios.

Note: if you add `[[noreturn]]` to a function that actually does return, the behavior is undefined. The compiler may not report an error, but the generated code may be nothing like what you expect.

------

## [[carries_dependency]]

This attribute was introduced in C++11 for dependency-chain propagation in memory ordering related to `std::memory_order_consume`. It is rarely used in practice—mainstream compilers (GCC, Clang) upgrade `memory_order_consume` straight to `memory_order_acquire`, which leaves this attribute nearly decorative. Unless you are writing lock-free data structures and need precise control over dependency-chain propagation, you can safely ignore it.

> **Verification**: Assembly tests confirm that GCC generates identical assembly for `memory_order_consume` and `memory_order_acquire` (both use a `movq` load, with no extra dependency-chain handling), which explains why `[[carries_dependency]]` has practically no effect in practice.

------

## Compiler Extension Attributes

Beyond the standard attributes, mainstream compilers also support compiler-specific attributes through namespace prefixes. These attributes are not standard, but they are useful on particular platforms:

```cpp
// GCC/Clang 扩展
[[gnu::always_inline]]           // 强制内联
[[gnu::hot]]                     // 标记为热点函数
[[gnu::cold]]                    // 标记为冷路径
[[gnu::format(printf, 1, 2)]]    // printf 格式检查
[[clang::fallthrough]]           // Clang 专用的 fallthrough

// MSVC 扩展
[[msvc::forceinline]]            // 强制内联
```

Use these attributes with care in cross-platform code. If you must use one, wrapping it behind a macro is the recommended approach:

```cpp
#if defined(__GNUC__)
    #define FORCE_INLINE [[gnu::always_inline]]
#elif defined(_MSC_VER)
    #define FORCE_INLINE [[msvc::forceinline]]
#else
    #define FORCE_INLINE
#endif

FORCE_INLINE void hot_function();
```

------

## Putting Attributes in the Right Place

An attribute placed in different positions has different meanings. Put it in the wrong spot and the compiler may ignore it, or apply it to the wrong target:

```cpp
// 函数属性——放在返回类型之前或声明符之后
[[nodiscard]] int func();      // 正确
int func [[nodiscard]]();      // 也正确（但不太常见）

// 变量属性——放在变量名之前
[[maybe_unused]] int x;

// 类属性——放在 class 关键字之后
class [[deprecated]] OldClass {};

// 枚举属性——放在 enum 关键字之后
enum class [[deprecated]] OldEnum {};

// switch case 属性——放在 case 内最后一条语句之后
switch (x) {
    case 1:
        do_something();
        [[fallthrough]];     // 注意分号
    case 2:
        do_more();
        break;
}
```

If you are unsure where an attribute belongs, cppreference is the most reliable reference.

------

## Reference Resources

- [cppreference: C++ attributes](https://en.cppreference.com/w/cpp/language/attributes)
- [cppreference: nodiscard](https://en.cppreference.com/w/cpp/language/attributes/nodiscard)
- [cppreference: maybe_unused](https://en.cppreference.com/w/cpp/language/attributes/maybe_unused)
- [cppreference: deprecated](https://en.cppreference.com/w/cpp/language/attributes/deprecated)
