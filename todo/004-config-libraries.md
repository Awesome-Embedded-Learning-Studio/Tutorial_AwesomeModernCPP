---
id: "004"
title: "配置库系列大纲"
category: content
priority: P1
status: draft
created: 2026-11-27
assignee: charliechen
depends_on: []
blocks: []
estimated_effort: medium
---

# 配置库系列大纲

本大纲规划一件事：在卷七工程实践新建配置主题的系列，讲 JSON、YAML、TOML 三种配置格式在 C++ 里怎么用。三个格式各配一个库：JSON 用 nlohmann/json，YAML 用 yaml-cpp，TOML 在对比篇里以 toml++ 轻量带过，不单独成篇。计划三篇正文，另有一篇统一配置层作为可选项，写不写等前三篇完成后定。

方向是 2026-11-27 定的。下一个迭代有三个方向，配置库系列先动手，另外两个是卷八 ai 的 tiny_ml 推进和卷四的 Eigen 案例，各有归属，不在本大纲里。nlohmann/json 在 `todo/035` 的总表里已定进卷九当读源码的样本，本系列只讲它的用法面，实现分析留给卷九，写的时候两边分开，同一个库两处讲法不重复。

证据来自 2026-11-27 的三路调研，由三个子代理并行完成，行为类断言全部在本机编译实测。版本基线：nlohmann/json 是 tag v3.12.0（2025-04-11），yaml-cpp 是 release 0.9.0（2026-02-04）加 master 快照 f473f3bd（2026-11-08 提交），toml++ 是 tag v3.5.1（master 快照 efd80e0，2026-11-22 提交）。编译环境 g++ 16.2.1、cmake 4.5.1，x86-64 Linux。三份调研笔记的全文存档在 `.cache/research/`（本地工作笔记，不入库），各篇要点后面标注了对应的笔记文件名。子代理笔记里的源码行号是实测记录，写进文章之前要对着当时的版本复核。

## 数据口径

- 规模数照 `todo/035` 的口径，数源文件（`.h`、`.hpp`、`.cpp`、`.c`、`.inl`）的个数和字节数，排掉测试、示例、文档、第三方目录，单位十进制 MB，查于 2026-11-27。
- 行为断言（异常消息、类型转换结果、格式控制效果）全部来自当天的编译实测，文章引用时保留实测环境说明。
- 各库的版本号、发布日期来自 GitHub Releases 和官方文档，调研当天核对过一次，写作前再核一次。

## 选型数据

| 库 | 规模 | 构建方式 | 最近提交 | 角色定位 |
|---|---|---|---|---|
| nlohmann/json | 79 文件，2.3MB | 纯头，另有单头发行版 | release 2025-04-11，develop 活跃 | JSON 代表，系列第一篇 |
| yaml-cpp | 94 文件，0.59MB，静态库约 1.25MB | 要编译，CMake target `yaml-cpp::yaml-cpp` | 2026-11-08 | YAML 代表，系列第二篇 |
| toml++ | include 51 文件，约 0.73MB，根目录单头 toml.hpp 19422 行 | 默认纯头，可分离编译 | 2026-11-22 | 对比篇里讲 TOML 时带过 |
| rapidyaml | 63 文件，1.1MB，含自家基础库 c4core | 要编译 | 2026-11-27 | 不展开，篇三提一句性能路线 |

补充说明三个版本事实。nlohmann/json 的 release 停在 2025-04-11，但 develop 分支活跃，3.13.0 尚未发布，作者博客里的提速数字出自未发布版本，写教程时不当已发布内容。yaml-cpp 的版本号只住在 `CMakeLists.txt` 里，头文件没有 version 宏，它的 tag 命名不统一（0.9.0 的 tag 叫 `yaml-cpp-0.9.0`，0.8.0 就叫 `0.8.0`），用 FetchContent 按 tag 拉取时要看准。toml++ 的真单头是仓库根目录的 `toml.hpp`，`include/toml.hpp` 并不存在，`include/toml++/toml.hpp` 是聚合头，两条 include 路径选一条用到底。

## Current Assets

- 卷七现有 14 个 md：CMake 基础系列（`ch00-cmake-fundamentals/`，内含 `find_package` 一篇）、交叉编译、编译器选项、链接器与链接脚本、file-copier 项目两篇、WSL 开发、Modules、MSVC 调试内部机制。没有一篇讲配置文件。
- 卷七的项目实战（file-copier）用到了需求与框架设计，但没有引入第三方库作为依赖管理的教学案例。
- `todo/035` 已定 nlohmann/json 进卷九小库样本（读源码定位），035 的「对现有 TODO 的改动」一节还计划给 `todo/016` 加 spdlog，与本大纲同卷但不相干。
- 三份调研笔记共覆盖：三格式规范现状与九维度对比、json 的类型系统与异常 id 体系、yaml-cpp 的类型模型与异常体系、toml++ 的单头用法与异常切换宏、四个库的规模与维护状态。

## Gaps

- 配置文件是工程里每天都碰的东西，教程没有一处系统地讲：格式怎么选、库怎么引入、类型安全怎么保证、读错了怎么办。
- 三个库的错误处理是三种流派：json 有异常和无异常两条路（无异常模式下解析失败返回 discarded 值），yaml-cpp 只有异常一条路，toml++ 用宏在两个 API 形态之间切换（无异常版返回 expected 风格的结果对象）。这个对照在别处没有讲过，是本系列最有教学价值的一条线。
- 配置文件特有的陷阱没有覆盖：YAML 的标量类型猜测（`yes` 静默变布尔、`012` 静默变八进制 10）、json 的隐式转换争议、toml++ 的强类型对照。这些都实测过，素材齐了但没有落点。

## Scope

- 在范围内：三篇正文的篇目要点与素材清单，配套代码示例的组织方式，004 自身从 draft 转 active 后关闭。
- 不在范围内：nlohmann/json 卷九读源码篇的规划（035 已经定了去处，写卷九时再细化）。rapidyaml 和 toml++ 的深入讲解不展开。tiny_ml 推进与 Eigen 案例是同迭代的另外两个方向。卷八和卷四的任何改动都不在本大纲。各篇的具体行文等成稿时定。
- 与 `todo/035` 的关系：035 的待定事项还没有走完审查，但配置库系列的方向是 2026-11-27 当面定的，不卡在 035 的审查进度上。035 涉及卷七的条目（spdlog 归位、CPS 现状更新）与本大纲互不阻塞，动手写文章时如果 035 已审完，按审完的口径对齐。

## 篇目规划

### 篇一：配置文件格式对比

落点卷七。素材对应 `.cache/research/format-comparison-notes.md`。这一篇不深入任何库，把三种格式的差异和选择讲清，给后面两篇开路。

- 三格式规范现状。JSON 讲 RFC 8259（2017-12，现行标准，无更新中的草案）。YAML 讲 1.2.2（2021-10 勘误，语言版本仍是 1.2），点出 1.2 相对 1.1 的关键行为变化：布尔词表收窄到 true/false、八进制要 `0o` 前缀、下划线数字写法取消、合并键 `<<` 从规范文本移除。TOML 以 1.0.0（2021-01）为基线讲，同时注明 1.1.0 已经发布（2025-12-18），实质变化四条（内联表可换行和尾逗号、字符串新增 `\xHH` 与 `\e` 转义、时间可省秒、措辞澄清），新语法在正文里单独标版本。
- 九维度对比表：注释、顶层类型、类型系统、挪威问题、锚点与合并键、多文档流、缩进敏感性、二进制数据、引用与自引用。这张表直接用调研笔记里的版本，来源标注规范条目。
- 典型生态位各给可核查的实例：YAML 对 Kubernetes 清单和 GitHub Actions workflow，TOML 对 Cargo.toml 和 pyproject.toml，JSON 对 VS Code settings 和 Web API。
- 选型建议三句话：要人手写、要注释、要类型不出意外的配置选 TOML。目标生态已经绑定 YAML 的场景直接跟 YAML，同时教一个习惯，想当字符串的值一律加引号，因为裸标量会被猜类型（PyYAML 实测 `yes` 变 True、`1:30` 变 90、`1.20` 变 1.2）。程序对程序的数据交换用 JSON，代价是人手写时没有注释。
- 结尾预告系列分工：JSON 用 nlohmann/json 讲，YAML 用 yaml-cpp 讲，两篇正文随后。

写作注意：TOML 1.1.0 的口径按已发布写，不要再写「1.1 是草案」。「常见解析器仍按 1.1 行为」这类表述保留 PyYAML 实测的限定，不扩大到所有解析器。

### 篇二：nlohmann/json 用法与类型安全

落点卷七。素材对应 `.cache/research/nlohmann-json-notes.md`。

- 版本基线 3.12.0。开篇交代 3.13.0 未发布，develop 分支的内容（json_document、新异常 id）不进正文。
- 引入方式与编译成本。CMake 三条路（find_package、FetchContent、add_subdirectory），目标名 `nlohmann_json::nlohmann_json`。单头版（25526 行聚合）和多文件版的关系，开发在多文件版进行，单头是发行形态。编译时间问题按官方数据讲（GCC 16 下单个翻译单元约 1.8 到 4.1 秒），缓解手段按官方收益排序：头文件改引 `json_fwd.hpp`（省 82%）、C++20 module、extern template。
- 访问三件套的行为矩阵，这是本篇的安全基础。`operator[]` 非常量版缺键插 null，常量版缺键是未定义行为。`at()` 越界抛 401，缺键抛 403。`value()` 缺键给默认值，但类型不符照样抛 302。四条实测异常消息原文进正文。
- 类型安全四层，从底讲到高。第一层是手写 `to_json`/`from_json` 自由函数，ADL 分派链讲清无限定调用怎么找到用户的函数，这是理解宏的前提。第二层是 `NLOHMANN_DEFINE_TYPE` 两套宏，NON_INTRUSIVE 类外用，INTRUSIVE 类内碰私有成员，宏生成的 from_json 缺键即抛 403，容错用 `_WITH_DEFAULT` 变体。第三层是 `adl_serializer` 特化，第三方类型和不可默认构造类型的出口，`std::optional` 3.12.0 起内置支持不用再写。第四层是枚举两个方向，默认按整数，`NLOHMANN_JSON_SERIALIZE_ENUM` 映射字符串。
- json_pointer（RFC 6901）讲 `~0`/`~1` 转义和深层取值，merge_patch（RFC 7386）带过。
- 错误处理自成一段：异常 id 分段体系（1xx 解析、2xx 迭代器、30x 类型、4xx 范围、5xx 其他），无异常模式（`JSON_NOEXCEPTION` 下 throw 变 abort，`parse` 的 `allow_exceptions=false` 配 `is_discarded()` 才是免异常的安全用法），`JSON_THROW_USER` 接管（嵌入式换成错误码的常规做法），`JSON_DIAGNOSTICS` 让异常带 JSON Pointer 路径。
- 隐式转换争议单独讲：默认开启的 `operator ValueType()` 带来的好写和误用，`JSON_USE_IMPLICIT_CONVERSIONS=0` 的项目级建议，4.0 翻转默认的计划。
- 保序 `ordered_json` 带过：实现是 vector 加线性查找，查找 O(n)，大对象逐键建立是二次复杂度（官方博客口径）。
- 已知局限诚实交代：性能定位便利优先（官方 roadmap 原话），和 simdjson、yyjson 的量级差距给官方博客的数字，编译时间的宏展开代价。

写作注意：迭代器对构造只收 basic_json 自己的迭代器，四种标准容器迭代器对编译失败的实测结论进正文，这个点凭记忆容易写错。char 数组成员经宏是字符串进、数组出，往返不安全，要提。卷九的源码素材（六个文件的行号清单）留在笔记里，本篇不碰实现细节。

### 篇三：yaml-cpp 与配置文件

落点卷七。素材对应 `.cache/research/yaml-cpp-notes.md`。

- 版本基线 0.9.0。开篇交代两件事，版本号只在 `CMakeLists.txt` 里，程序化拿版本读不了宏。tag 命名不统一，FetchContent 按 tag 拉取要看准。
- 引入方式与 json 对比：没有纯头用法（实测只加 include 路径链接失败），要编译，CMake target 用带命名空间的 `yaml-cpp::yaml-cpp`（旧名挂了废弃标记，0.10.0 移除）。静态库 1MB 量级。这一段和篇二的「拖一个头就能跑」构成引入成本的对照。
- 类型模型：五值枚举 `Undefined、Null、Scalar、Sequence、Map`，第一个是 Undefined 这一点影响后面的判断写法。标量惰性求值（存字符串，`as<T>` 时才转）。缺键返回 Undefined 节点不抛，越界下标同样。一个实测的不对称行为单独提：默认构造的 Node 调 `as<std::string>` 不抛，返回字符串 `null`，所以转任何类型前先 `IsDefined`。
- 读取入口:`YAML::Load` 和 `LoadFile` 的区别用实测案例讲，`Load("config.yaml")` 把参数当 YAML 内容解析得到标量，不是打开文件，初学者第一课。
- 类型安全与 json 对照着讲，这是两篇之间的桥：yaml-cpp 没有 DEFINE 宏那样的等价物，自定义 struct 手写 `convert<T>` 特化实现 `encode`/`decode`，实测代码直接用。写回方向不用手工调 encode，赋值和 push_back 自动走。
- 错误处理与篇二对照：异常体系列清单（`BadFile`、`ParserException`、`BadSubscript`、`TypedBadConversion` 等，定义都在 exceptions.h），实测消息原文进正文。只有异常一条路，官方没有无异常模式，禁异常的嵌入式项目要先想清楚。release notes 说缺键该抛 InvalidNode，实测仍抛 TypedBadConversion，教学按实测行为写，不当承诺依据。
- 布尔与数字的两张实测表整段进正文，这是 YAML 配置课最值钱的十分钟：`as<bool>` 对 `yes`/`on`/`y` 返回 true、对 `norway` 抛异常（比传说的挪威问题收敛，机制是词表写死加大小写规则）。`as<int>` 对 `012` 返回 10（前导零按八进制），对 `1_000`、`1e3`、`0b101` 抛异常不截断。口径写「自称 1.2、兼容 1.1 习惯」，bool 词表来自 1.1，`0o` 八进制来自 1.2，源码位置在笔记里。
- 进阶能力实测边界。锚点和别名解析正常。合并键 `<<` 不支持，被当成普通键名留在 map 里，默认值继承的示例要绕开。多文档流 `LoadAll` 一次读出 vector。Emitter 的 `SetIndent` 和 Flow 风格实测生效。
- 局限诚实交代。性能量级差距给 rapidyaml 基准页的数字（解析约 30 倍、发射约 150 倍），注明这是对方自家的数据。线程安全零承诺，README 和 wiki 没有任何 thread-safe 字样，教学建议每线程独立对象或外面上锁。

写作注意：篇三动笔前按当时的 yaml-cpp 版本重核布尔词表和前导零行为，这批行为在 0.9.0 里刚修过一批（`\r` 行尾、LoadAll 死循环），版本前进时要重测。与 nlohmann/json 的对照点（引入成本、类型安全写法、错误处理流派）在两篇里各讲一半，各留一句指向对方。

### 篇四（可选）：统一配置层与 schema 校验

写不写等篇一到篇三完成后再定。如果写，主题是把三个库藏在一层接口后面，讲配置的结构化校验（必填键、类型约束、默认值回退），素材基础是三库的类型安全机制对照。本大纲不为它定篇目。

## 配套代码

- 示例放 `code/volumn_codes/` 卷七的目录，照仓库惯例逐目录构建，仓库没有根 CMakeLists。
- yaml-cpp 的示例要带完整的构建脚本（它要编译），演示 find_package 或 FetchContent 二选一，FetchContent 的 tag 写 `yaml-cpp-0.9.0`。json 的示例演示纯头引入和 FetchContent 两种。toml++ 的示例演示单头直接编译。
- 所有示例入库前编译实测，按金科玉律在验证记录里写明编译器版本、库版本、运行输出。验证代码只写 `/tmp`，不在项目目录跑构建。

## 待定事项

1. **篇四写不写。** 等前三篇完成后按篇幅和读者反馈定。
2. **json 的版本基线策略。** 建议 3.12.0 基线动笔，3.13.0 发布后补一节变化速览，不等它。理由：develop 已在长 3.13 的内容，但发布日期没有承诺，等下去篇二永远开不了工。
3. **toml++ 对 TOML 1.1.0 新语法的支持。** 调研没测它的 `TOML_ENABLE_UNRELEASED_FEATURES` 开关（默认 0）。对比篇提 TOML 1.1.0 时，这个开关要不要实测一轮，写篇一当天定。
4. **rapidyaml 在篇三的深度。** 建议一句话提及性能路线就收，不开小节。yaml-cpp 和 rapidyaml 的详细对照属于 035 框架下的后续选题，不在本系列。
5. **篇一和篇三谁先动笔。** 两篇素材都已齐，互不依赖。建议篇一先写，因为它定口径（版本基线、术语），后面两篇引用它。

## Acceptance

- [x] 三库与格式调研收尾（2026-11-27）。json、yaml-cpp、格式对比三份笔记编译实测完毕，存档在 `.cache/research/`。规模数据按 035 口径重核。
- [ ] 篇目要点经用户审阅，本文件从 draft 转 active。
- [ ] 每篇动笔前 web search 复核版本号与发布日期（json 的 3.13.0 是否已发布、yaml-cpp 是否有 0.10.0、TOML 是否有 1.2）。
- [ ] 每篇示例编译实测并记录编译器与库版本。
- [ ] 篇三动笔时按当时版本重核布尔词表、前导零、合并键三项行为。
- [ ] 篇二动笔时确认 3.13.0 状态，未发布则维持 3.12.0 口径。
- [ ] 三篇完成后建 index，确认每篇能从站点导航到达。
