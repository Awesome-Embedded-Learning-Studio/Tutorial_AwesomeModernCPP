---
title: "Chrome 深入研读大纲"
status: draft
created: 2026-12-11
assignee: charliechen
---

# Chrome 深入研读大纲

本大纲规划卷九 Chromium 线的下一条主线：读哪一块、怎么读、读到什么算完。用户 2026-12-11 把「开源项目 Chrome 深入研读」定为下一代的新项目之一。nlohmann/json 线另有贡献者在推进（S.Tian，#360 起），本大纲不碰。

## 定位

卷九用真实开源项目的源码学工业级 C++ 的设计与实现。Chromium 线是主项目，每个系列读一个组件，full 路径讲设计，hands_on 路径带读者手写一个最小实现。

## Current Assets

- 四个系列 55 篇（不含 index）：OnceCallback 16、WeakPtr 16、flat_map 15、no_destructor 8，目录在 `documents/vol9-open-source-project-learn/chrome/`。四个系列的首页都已列出完整教程和进阶指南，配套示例和测试覆盖范围仍需核对。
- 最近一次实质改动 2026-09-27（#269），系列建于 2026-06 到 07（#62、#98）。英文镜像 55 / 58，缺的 3 篇。
- 四个系列的首页都没有写读的是哪个版本或哪个提交的 Chromium。
- 配套代码在 `code/volumn_codes/vol9/chrome_design/`（如 `test/test_once_callback.cpp`、`16_weak_ptr_skeleton.cpp`）。
- 卷八的指针语义系列（`documents/vol8-domains/cpp-deep-dives/pointer-semantics/`，6 篇）第 4 篇叫 chrome-weakptr，已经引了 Chrome 的 WeakPtr。

## Gaps

- 四个系列读的 Chromium 版本没定，源码会漂，读者按文章找源码可能对不上。
- 没有下一条主线。六月规划的候选是 TaskRunner 与 sequence 主线（价值最高、规模风险大、依赖卷五并发主线）和工业级并发专题（Asio、Folly、moodycamel）。
- 四个系列之外没有「读 Chromium 的方法论」入口，六月规划的 I1 源码阅读方法论导论没写。
- 卷八指针语义系列和卷九 WeakPtr 系列各讲一遍 Chrome 的 WeakPtr，分工没写清。

## Scope

- 在范围内：下一条主线的选型，固定版本的办法，每个系列的 full 与 hands_on 怎么分，和卷五、卷八的分工。
- 不在范围内：nlohmann/json 线（他人推进），小库候选池（等 `../vol7-engineering/lib-selection.md` 审完），工业级并发专题的启动时间（等卷五）。

## 方案

### 固定版本

每个系列的首页写明读的 Chromium 提交号（完整 SHA）和 milestone。源码链接用 chromium.googlesource.com 的固定提交地址，不用 main。

### 下一条主线的候选

| 候选 | 读什么 | 前置 | 规模 |
|---|---|---|---|
| TaskRunner 与 sequence（建议） | `base/task/`：PostTask、TaskRunner、SequenceManager、MessagePump、RunLoop | 卷五的消息循环、线程、互斥 | 大，分三个系列 |
| scoped_refptr 与 refcounted | `base/memory/ref_counted.h`：侵入式计数、线程安全开关、与 `std::shared_ptr` 的对比 | WeakPtr 系列 | 中 |
| base::Location 与堆栈 | `base/location.h`：FROM_HERE 宏、栈回溯 | 无 | 小 |

建议 TaskRunner 与 sequence。理由：六月规划判它价值最高，OnceCallback 系列已经讲了回调，TaskRunner 是回调被投递到哪里的下半截，读者顺着 OnceCallback 接得上。规模大就拆：第一个系列读 PostTask 与 TaskRunner 接口，第二个读 SequenceManager 的调度，第三个读 MessagePump 与平台层。

### 分工

- 卷五讲并发的语言和标准库层，卷九读 Chromium 在这之上怎么组织任务。
- 卷八指针语义系列讲「为什么需要弱指针」，第 4 篇引 Chrome。卷九 WeakPtr 系列讲 Chrome 怎么实现。两边各留一句指向对方。
- 方法论导论一篇放卷九入口，合并原「可迁移经验」与「不要照搬」两个索引页。

### 每个系列的形状

沿用现有的双路径：full 路径按「接口、数据结构、关键流程、取舍」读，hands_on 路径手写一个砍掉平台细节的最小实现，配单元测试。每篇贴的源码片段注明文件路径和提交号。

## 工作顺序

1. 四个已有系列的首页补提交号，缺的 3 篇英文镜像登记到 `../verification-release/`。
2. 方法论导论一篇。
3. TaskRunner 主线第一个系列：PostTask 与 TaskRunner。
4. 第二个系列：SequenceManager。
5. 第三个系列：MessagePump 与平台层。

## Dependencies

- TaskRunner 主线依赖卷五的并发主线成熟，尤其结构化并发一篇（`../vol5-concurrency/`）。卷五那篇没写之前，第一个系列可以先读接口。
- hands_on 工程在 `code/volumn_codes/vol9/chrome_design/`，新系列的工程要和 build-examples.yml 的 host 构建对上。
- nlohmann/json 线由他人推进，有交叉的地方只链接不改。

## Acceptance

- [ ] 每个系列首页写明 Chromium 提交号和 milestone。
- [ ] 下一条主线的第一个系列上线，full 加 hands_on 都齐，hands_on 工程能编译、测试通过。
- [ ] 方法论导论上线，入口页链到它。
- [ ] 卷五、卷八指针语义、卷九 WeakPtr 三处互相指向。
- [ ] 待定事项逐条有定论，从 draft 转 active。

## 待定事项

1. **下一条主线。** 建议 TaskRunner 与 sequence，拆三个系列。
2. **新系列要不要同时写完整教程和进阶指南。** 现有四个系列的首页都有两条入口。新系列是否沿用，要在确定首批范围时一并审议。
3. **固定版本的粒度。** 整条线一个提交号，还是每个系列一个。建议每个系列一个，首页写。
4. **和工业级并发专题的先后。** TaskRunner 读完再开 Asio、Folly，还是并行。
