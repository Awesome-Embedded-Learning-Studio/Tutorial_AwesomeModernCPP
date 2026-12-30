---
title: "文档站点质量环"
description: "投稿 PR 一开，检查自己挂上来：lint.yml 查排版与 frontmatter，content-quality.yml 用七个检查器查链接、代码引用、标签与图片，build-examples.yml 的 paths 过滤不惊动纯文档改动，检查全过才合入，合入 main 后 deploy.yml 自动发布，一份稿子的质量环本篇走完"
chapter: 7
order: 4
tags:
  - host
  - cpp-modern
  - advanced
  - 实战
difficulty: advanced
platform: host
cpp_standard: [20]
reading_time_minutes: 20
prerequisites:
  - "vol7 ch06 03: 版本管理与发布"
  - "vol7 ch06 01: GitHub Actions 基础"
  - "vol7 ch05 01: 静态分析"
related:
  - "GitHub Actions 基础"
  - "版本管理与发布"
  - "静态分析"
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 文档站点质量环

您往本仓库投一篇稿，PR 一开，不用通知任何人，几份检查自己挂上来，结果直接写在 PR 页上。哪几份醒过来、各查什么、查到的问题改在哪、合入之后站点怎么更新，本篇把这圈走完。前三篇交到您手里的工具在这里各就各位：《GitHub Actions 基础》[basics]立过三段骨架与触发写法，《以本仓库的 workflow 为案例》[cases]精读过三份重头文件，《版本管理与发布》[release]讲过合入之后的发布去向。

环上的检查都是旧相识。markdownlint 与 frontmatter 校验的整份 YAML 第 1 篇贴过，示例编译的四条线第 2 篇精读过。这一篇添的是它们在投稿流程里的排布：谁在哪个时机被惊动，一份稿子从打开 PR 到出现在站点上要过哪几层，卡在哪层就停在哪层。咱们按一份稿子的行进顺序走，走完您回头看，环就在那里。

## 一篇稿子的旅程

旅程从您推送分支、打开 PR 那一刻起。GitHub 收到事件，把仓库里每份 workflow 的 on 拿出来对一遍，触发条件对得上的开工，对不上的接着睡。机制第 1 篇讲过，这里换个视角看它：您此刻不在学语法，您在看六份文件对眼前改动各持什么态度。

一份只动 documents 下 markdown 的投稿，六份的反应咱们列成表，触发条件都从原文件摘的：

| workflow | 触发条件 | 对纯文档 PR 的反应 |
|---|---|---|
| lint.yml | PR 指向 main | 开工，跑 markdownlint 与 frontmatter 校验 |
| content-quality.yml | PR 带 paths 过滤 | 开工，paths 名单里有 documents 下的 markdown |
| build-check.yml | PR 指向 main | 开工，站点照您的稿子构建一遍 |
| build-examples.yml | PR 带 paths 过滤 | 不动，paths 名单全在 code 一侧 |
| pdf.yml | PR 打上 export-pdf 标签才触发 | 不动，普通 PR 不带标签 |
| deploy.yml | push 到 main | 不动，它在合入之后才接手 |

开工的是三份。lint.yml 与 build-check.yml 不带 paths 过滤，on 里只写目标分支，指向 main 的 PR 一律跑，不管您改的是文档还是代码。不挑活的原因在分量上：两份加起来 100 行，干的都是轻量活，对任何 PR 都把一遍底。content-quality.yml 同样轻，却写了 paths，道理放到下一层展开，这里记下现象：它的检查范围贴着文档与文档数据，名单收得窄，跟它无关的改动不惊动它。

改动落在 code/ 的投稿，咱们把表反过来读：build-examples.yml 四条构建线开跑，content-quality.yml 接着睡，lint.yml 与 build-check.yml 照样开工。paths 的收放第 2 篇讲过了，这里补的是整张表的读法：检查跟着改动走，文档的事惊动文档的检查，代码的事惊动代码的编译，互相不替班。

又改文档又改代码的投稿，两边的检查一起醒：文档侧照表跑，四条构建线也开动。咱们投稿时把改动收在 documents 里，检查跑得快，评审的人看的 diff 也干净，文档与代码搅在一个 PR 里，两边的意见容易缠在一起。

推 main 不走 PR 的改动呢，表上三份开工的检查一份都不惊动，它们只认 pull_request 事件，直推的内容绕开检查直接进发布线。仓库的日常是走 PR 的，这个事实咱们指出来，您设计自己工程的流程时自己掂量。

开工的检查跑完，结果挂在 PR 页上，一份一个状态，过了是勾，挂了是叉。点开叉能看日志，停在哪一步、报了什么，第 1 篇带您看过那个页面。勾挂齐，稿子轮到评审的人细读。叉挂着，评审多半请您回头修，修什么、怎么修，日志里写着。修改再跑的往返不限次数，您推十轮，检查跟十轮，每轮各记各的，历史都留在页面上。

检查与评审在这页面上分工明确：机械的对错归检查，勾与叉替评审的人把头一道筛完。措辞好不好、例子贴不贴题，归人，您收到的评审意见因此多半在内容上，行尾空格、断链一类杂音，检查在有人开口之前就消化掉了。

勾挂齐、评审点头，PR 合进 main。对 deploy.yml 来说，合入就是一次 push 事件，咱们看着发布线醒过来：构建站点，把产物发上 GitHub Pages，链路细节《版本管理与发布》[release]精读过。站点内容跟着合入换新，一份稿子的旅程到这里收尾。

这篇标题里的环，咱们把名字兑现成流程：投稿进圈的那一步是打开 PR，圈里把关的是文档检查与站点构建，出圈的那一步是合入，收尾的是自动发布。圈上每个位置，前三篇都单独讲过，本篇把它们按投稿的时序串起来。下一层看文档侧的三层检查：每层查什么，为什么分开立。

## 三层文档检查

三份开工的检查里，两份整层管文档：markdownlint 管排版，validate_frontmatter.py 管元数据。check_quality.py 是第三层，管内容之间的关联，链接、引用、图片、标签都归它。三层的侧重点各不相同，咱们一层一层认，末尾交代一处重叠。

三层的工具与对象，咱们并排摆一眼：

| 层 | 工具 | 查什么 | 在哪跑 |
|---|---|---|---|
| 排版 | markdownlint | markdown 写法规范 | CI 的 lint.yml，本地 pre-commit |
| 元数据 | validate_frontmatter.py | frontmatter 的字段与标签 | CI 的 lint.yml，本地 pre-commit |
| 内容关联 | check_quality.py | 链接、代码引用、图片、标签、阅读时长 | CI 的 content-quality.yml，本地手动 |

### markdownlint：排版这一层

lint.yml 的第一个 job 叫 markdown-lint，整份 YAML 第 1 篇贴过，咱们这里不重贴，只认它的检查对象。工具是 markdownlint-cli2 的官方 action，配置指到`documents/.markdownlint.json`，globs 把 documents 下的 markdown 全收进来，index.md 排除在外。它查的是 markdown 写法本身的规范：标题层级跳没跳，列表缩进齐不齐，代码围栏配没配对，行尾有没有拖多余的空格。这类问题文章读着未必受影响，diff 与渲染会出乱子。

配置咱们整份贴出来，29 行，跟仓库根的文件逐字一致：

```json
{
  "default": true,
  "MD013": false,
  "MD024": {
    "siblings_only": true
  },
  "MD033": false,
  "MD041": false,
  "MD012": {
    "maximum": 3
  },
  "MD004": {
    "style": "dash"
  },
  "MD007": {
    "indent": 2,
    "start_indented": false
  },
  "MD010": {
    "code_blocks": false
  },
  "MD001": false,
  "MD025": false,
  "MD035": false,
  "MD036": false,
  "MD046": false,
  "MD060": false,
  "MD014": false
}
```

读法跟 workflow 一个思路：default true 把官方规则集整个打开，底下的条目是仓库对个别规则的改判，false 是关掉，写成对象的是收细条件。咱们挑几条有意思的念。

MD013 是行长限制，关掉的理由好懂：中英混排的段落，行长拿一个统一数字卡不合适。MD041 要求文件头一行是标题，本仓库每篇文章以 frontmatter 开头，放在这里天然不成立，咱们把它关掉。MD024 管重复标题，仓库把它收细成 siblings_only：兄弟之间不重名就行，不同小节各有一个“示例”小标题，它不拦。

MD012 限连续空行，最多允许 3 个。MD004 定列表符号的风格，统一用短横线。MD007 管嵌套列表的缩进，定成每层 2 格。MD010 查代码块里的硬 Tab，仓库把 code_blocks 设成 false，代码块里的缩进豁免，缩进在代码里常常是语义。剩下的关闭项各有各的理由，您到 markdownlint 的官方文档里按编号查，每条规则都有名字与说明，出处收在参考资料。

排版单独立一层，理由跟第 5 章[《格式化与自动化》][format]那篇同源，咱们在那一篇就认过：机器能判的对错，别让评审的人花眼力。列表符号用哪个、空行多一个少一个，为这个来回写评审意见不值当，定进配置，机器一遍扫平，人的注意力留给内容本身。

工具本身咱们也认一下，仓库里有同源的两个：pre-commit 本地跑的是 markdownlint-cli，CI 的 lint.yml 跑的是 markdownlint-cli2 的 action。两个是不同的命令行工具，规则编号同一套，读的是同一份 `documents/.markdownlint.json`，本地提交时过一遍，CI 再过一遍，口径是一致的。

::: tip 只查一个文件
整仓扫描嫌慢的话，您在 `markdownlint --config documents/.markdownlint.json` 后面跟单个文件的路径，它就只查路径上的文件，配置还是读`documents/.markdownlint.json`。咱们改一篇查一篇，节奏快很多。
:::

### frontmatter 校验：元数据这一层

lint.yml 的第二个 job 叫 validate-frontmatter，跑的是 `scripts/validate_frontmatter.py`。查的对象是每篇文章开头两道三横线之间的元数据块。title、chapter、order 三个字段必填，缺一个报 error。chapter 要落在 0 到 100 之间，order 不能是负数。difficulty 只认三档，beginner、intermediate、advanced，出了名单就报错。tags 逐个对白名单，名单外的记 warning。您此刻读的这篇文章，开头就有这么一块，本章前两篇也各有一块。

元数据值得单独一个 job，因为站点的结构靠它撑着。侧边栏的排序读 order，章节归位读 chapter，标签索引页读 tags。字段错了，文章正文可能读着毫无异样，站点的导航却歪了。咱们把这层守的东西说清：站点后台数据的质量，跟文章好不好看没有关系。

tags 的白名单有一份单一数据源：`scripts/tags.json`。校验脚本从 `scripts/tags.py` 里 import 白名单，content-quality 的检查器 import 的是同一个模块，站点的标签索引页生成器读的也是同一份 JSON。补一个标签只改一处，三处消费自动同步。这个设计是历史教训换来的，咱们把 tags.py 的模块注释转述给您：早年两份白名单各管各的，不同步，content-quality 的 CI 挂过，单一数据源就是为根治它而立。

校验的范围咱们也交代：脚本一次跑全仓库，不收文件参数，pre-commit 里的写法就是整仓过一遍。index.md 这类导航页免检，tags.md、bookmarks.md 两个站点工具页也在免检名单里，它们不是文章，元数据结构跟正文不同。

跑校验有个前提容易忽略：字段检查靠 pyyaml 读 YAML。环境里缺了 pyyaml，脚本不报错，降级成只查边界，字段内容查不了，安装脚本里专门有提示。咱们本地用仓库自带的 `.venv`，PyYAML 就位，这一层不会悄悄变松。

### check_quality.py：内容这一层

第三层管得最宽。content-quality.yml，33 行，六份 workflow 里最短的一份，咱们整份贴出来，跟仓库逐字一致：

```yaml
# Content Quality Workflow
# Runs comprehensive quality checks on documentation Markdown files

name: Content Quality

on:
  pull_request:
    paths:
      - 'documents/**/*.md'
      - 'scripts/check_quality.py'
      - 'scripts/tags.py'
      - 'scripts/tags.json'
      - '.github/workflows/content-quality.yml'

jobs:
  quality-check:
    name: Quality Check
    runs-on: ubuntu-latest

    steps:
      - name: Checkout repository
        uses: actions/checkout@v4

      - name: Set up Python
        uses: actions/setup-python@v5
        with:
          python-version: '3.11'

      - name: Install dependencies
        run: pip install pyyaml

      - name: Run quality checks
        run: python3 scripts/check_quality.py documents/
```

结构跟第 1 篇的三段骨架完全对得上，有分别的地方咱们挑出来念。on 带 paths，名单五条：documents 下的全部 markdown，check_quality.py 与 tags.py 两个脚本，tags.json 一份数据，外加 workflow 文件自己。文档的改动惊动它，它自己的脚本改动也惊动它，检查器升级之后，靠它把关的 PR 重新过一遍，这个安排您在 build-examples.yml 里见过同款。步骤四步：检出，装 Python 3.11，装 pyyaml，跑 `python3 scripts/check_quality.py documents/`。命令末尾的 documents/ 是扫描范围，整棵文档树归它。

check_quality.py 全文 603 行，里面排着七个检查器。默认跑哪几个，源码里一段清单说了算，咱们摘出原文件第 473 到 485 行：

```python
    # Initialize checkers that need root context
    int_link_checker = InternalLinkChecker(directory)
    img_checker = ImageReferenceChecker(directory)

    checkers: List[QualityChecker] = [
        FrontmatterChecker(),
        CodeReferenceChecker(),
        int_link_checker,
        # ExternalLinkChecker is expensive; skip unless explicitly requested
        TagConsistencyChecker(),
        img_checker,
        ReadingTimeChecker(),
    ]
```

清单里没有 ExternalLinkChecker，注释写明了原因：开销大，默认跳过，要显式请求才跑。CI 跑的正是清单里的检查器，外链检查不在其中，这个事实咱们照实记。

七个检查器咱们一个一个认，每个一小节，报 error 还是 warning 都注明。

#### FrontmatterChecker：元数据的汇总版

元数据检查在质量报告里再来一遍。必填的 title、chapter、order 缺一个记 error，description 与 tags 两个推荐字段缺了记 warning，chapter 的取值范围、order 的正负、difficulty 的档位，也归它核对。跟 lint.yml 那一遍的分工，咱们替您指明：validate_frontmatter.py 是独立脚本，本地与 pre-commit 里单独能跑。这一遍跟着质量报告走，一份输出里元数据的问题也带上，两处对同一件事的处罚还不一样，标签那一小节正好是个例子。

#### CodeReferenceChecker：代码引用

教程文章跟代码仓库长在一起，正文里到处是指向代码文件的链接。这个检查器把地址带 `code/` 或者 `.cpp`、`.h` 这类后缀的链接逐个找出来，按文章所在目录解析相对路径，文件不存在就记 error，行号给到链接所在的那一行。它还认一种片段插入的写法，本仓库没有用到，咱们不展开。

#### InternalLinkChecker：站内链接

文章之间的相对链接，断一条读者就走到空页面。这个检查器开工时把扫描范围里的 markdown 与图片全数登记成索引，然后逐条核对文章里的相对链接，索引里对不上的记 error。VitePress 的两种省写法它都认：链接不带后缀，它补上 .md 再查。链接写成目录，它去查目录下的 index.md。写在代码块里的链接不核对，代码块是示例，不是路标。

登记进索引的不止 markdown 文章，png、jpg、svg 这类图片也在索引里，链接指向图片的同样核对。扫描哪个目录，索引就建在哪个目录上，咱们本地自查时传 documents/，它对的就是整棵文档树。

#### ExternalLinkChecker：外链

外链检查对每个 http 链接发一次 HEAD 请求，十秒超时，打不开或者状态码到 400 以上，记一条 warning。它只警告不报错，外链的死活不归仓库管，网站改版、文章搬家，都不是投稿人能左右的。您在前面的源码摘录里看到了，它默认不在扫描队伍里，加 `--check-external` 参数才跑。

CI 里不跑它，省的是机器时间，也留了一层空当：外链死链不拦 PR，站点上挂着打不开的链接是可能的。咱们把这层空当指出来，您自己的工程可以把 `--check-external` 放进定时任务，隔一阵全量核一遍，日常 PR 保持轻快。

#### TagConsistencyChecker：标签

frontmatter 的 tags 逐个对白名单，名单之外记 error。这一项正好是两处口径不一样的例子，validate_frontmatter.py 把不认识的 tag 记 warning，这里的检查器记 error。仓库现状如此，咱们照实记，您投稿时按严的一边准备，两边都过。

#### ImageReferenceChecker：图片

图片的核对比链接多两层，咱们分头看。头一层照链接的路数走，引用的文件要真实存在，缺了记 error。第二层看格式与体积，扩展名不在常见清单里的记 warning，png、jpg、jpeg、gif、svg、webp、drawio，这些格式都算常见。单张超过 2MB 的也记 warning，大图直接进文章，页面的加载跟着受累。HTML 标签里嵌的视频与图片资源它也过一遍，写法换了，核对不换。

#### ReadingTimeChecker：阅读时长

frontmatter 声明了 reading_time_minutes 的文章，它按字数折算一遍：中文 300 字算一分钟，英文 200 词算一分钟，代码块按一半速度计。声明的值跟估算差出一半以上，记一条 warning，提醒您声明的时长跟正文的长短对不上。脚本还带 `--fix` 参数，能把这个字段按估算重写，整个脚本能自动修复的只有它，别的 warning 它不动手。

扫描的范围也有边界，咱们交代一下：index.md 这类导航页不在扫描之列，images 目录整个跳过，检查器看的是一篇一篇的正文。

报告的样子咱们照脚本的打印语句描出来，数字是编的，格式是一致的：

```text
============================================================
Content Quality Report
============================================================
Files scanned:  217
Issues:         2

ERRORS:
------------------------------------------------------------
  [internal_link] documents/vol7-engineering/chapter06-ci-release/04-x.md:42 - Broken internal link: [上一篇](03-none.md)
  [image_reference] documents/vol1-fundamentals/ch01/01-start.md:8 - Image not found: ../images/missing.png

Result: FAILED (2 issue(s))
```

方括号里是检查器的名字，跟着文件与行号，末尾一句英文说明。全过时它也直说，All checks passed 一行收场，您本地自查看到的报告，跟 CI 日志里的形状相同。数字是咱们编的，格式是照打印语句抄的，您本地跑一遍就能对上。

质量检查怎么算过、怎么算挂，答案在脚本的收尾逻辑里：error 与 warning 相加，只要不为零，进程退出码就是 1，workflow 的步骤跟着失败，PR 上就是一个叉。这一层连 warning 都拦，一张超大的图片、一个偏差过大的阅读时长，都会挡在合入之外。比 markdownlint 严，这是设计选择：排版的小毛病影响观感，引用断了、图片没了，影响的是读者真的会点过去的路径。

三层的分工到这里齐了。markdownlint 守排版，机器好判、意见好统一的对错交给它。validate_frontmatter.py 守站点后台数据的形状，字段错一点，导航歪一片。check_quality.py 管内容之间的关联，链接、引用、图片、标签，查的都是文件与文件之间对得上对不上。挂了哪层，日志会告诉您改哪层，三层互不替班。

### 拿本篇当样本

元数据检查正好有现成的样本，您此刻读的这篇。开头两道三横线之间，title 填文章标题，正文第一行的大标题跟它一字不差。chapter 填卷号，卷七的文章都写 7，order 填章内的篇序，本篇是第 4 篇，就写 4，三个必填字段这样用。

tags 四个，host 表平台无关，cpp-modern 与 advanced 表主题与难度，实战表内容类型，全在白名单里，TagConsistencyChecker 逐个对得上。prerequisites 与 related 是给站点导航用的可选字段，缺了不拦，写上了读者顺着链接找得到来路，咱们按仓库已有文章的样子填的。

reading_time_minutes 声明 20，ReadingTimeChecker 按它的折算法核对，偏差过半才提醒。声明值咱们按同类篇目的惯例定的，折算差多少，CI 头一回跑这稿时就见分晓。

投稿若是社区来稿，还有 contributors 字段管署名，github 用户名加角色，维护者整理时补。缺了它不报错，页面显示最早一条 git 提交来源，同样有据可查。您投稿时照这篇的样子填，哪项归哪个检查器管，本篇都交代过了，填错什么，日志会替您指出位置。

## C++ 示例的编译检查

文档站点不全是 markdown。文章教的代码示例住在 code/ 下，是独立的 CMake 工程，正文引用它们、讲解它们，工程编不过，文章教的就是编不出来的东西。这类检查不归文档三层，归 build-examples.yml，第 2 篇精读过，咱们回指不重讲：四个 job 四条构建线，host、MSVC、MinGW、STM32 交叉编译。paths 把触发范围收得很窄，code 下的工程、构建脚本、workflow 文件自己，外加一个子模块，就这几样。

paths 在这一环的作用值得单独念一句：纯文档的投稿，四条构建线一个都不动，机器时间留给真正动代码的 PR。反过来，碰了 code/ 的投稿也躲不开文档检查，lint.yml 与 build-check.yml 不筛 paths，照样开工。各守各的依据，咱们摆在一起：文档三层看您写了什么，链接与引用对不对得上仓库。示例编译看您教的代码能不能编。两层合起来，是本仓库对教程文章的质量定义：文章写得规范，链接与引用对得上真实存在的文件，教的代码真的编得过。缺了哪一层，教程都可能教错。

编译的成本也有人管。ccache 把编译缓存存起来，命中的部分不用重编，key 与兜底的写法第 2 篇讲过。缓存与 paths 过滤一起把开销压住，咱们看到的效果是，重活只在必要的改动上花机器时间。

## 环怎么闭上

把旅程按检查的视角再走一遍。PR 开出来，文档三层与站点构建同时挂上，某项挂红，日志指到具体的文件与行，您照着修。修好推上去，检查重跑，勾挂齐，评审合入。main 上的新提交惊动 deploy.yml，站点构建、发布，GitHub Pages 上的内容换新。整圈走完，站点上出现的每一页，都是把检查过完的那一版。

环的把关位置在合入之前，这是它跟第 5 章本地链路最大的分别。检查挂在 PR 上，叉摆在评审的人眼前，谁打开页面都看得见。内容合进 main 之后，这些检查不再跑，改走发布线。所以咱们说，一份稿子想上站点，得在圈里把检查过完，站点上不会出现没过检查的东西。GitHub 的仓库设置里还能把“检查必须通过”设成合入的硬条件，那一层归设置页管，不在 workflow 文件里，本篇的口径停在文件能看到的部分。

CI 跑的命令，本地全能跑，这是环上省时间的一段。markdownlint 用同一份 `documents/.markdownlint.json`，validate_frontmatter.py 与 check_quality.py 都是仓库脚本，咱们在本地一条命令就能调起来。投稿之前在本地过一遍，花不了几分钟，换一轮 CI 往返的时间，叉少挂一次，PR 页面也干净。

::: tip 本地的自查命令
投稿前的自查照 CI 的口径跑：`python scripts/check_quality.py documents/`，外加 `python scripts/validate_frontmatter.py`。CI 用 Python 3.11 加 pyyaml，本地用仓库自带的 `.venv`，两边口径一致。markdownlint 那一道，仓库的 pre-commit 配置已经带上，`pnpm hooks:install` 装好之后，提交时自动跑。check_quality.py 不在 pre-commit 的名单里，投稿前要您自己记得跑。
:::

### 本地圈的全家福

本地圈不只有 markdownlint。`.github/.pre-commit-config.yaml` 把提交前的自动检查排成一队，咱们把跟文档相关的两段摘出来。markdownlint 那一段，原文件第 4 到 11 行：

```yaml
  # Markdown linting
  - repo: https://github.com/igorshubovych/markdownlint-cli
    rev: v0.38.0
    hooks:
      - id: markdownlint
        args: ['--config', 'documents/.markdownlint.json']
        files: '^documents/.*\.md$'
        exclude: '^documents/.*\bindex\.md$'
```

frontmatter 校验住在同一份配置的 local 一节里，咱们摘出原文件第 29 到 34 行：

```yaml
      - id: validate-frontmatter
        name: Validate frontmatter
        entry: node scripts/run_python.mjs scripts/validate_frontmatter.py
        language: system
        files: '^documents/.*\.md$'
        pass_filenames: false
```

pass_filenames 写成 false，参数不收单个文件，每次整仓过一遍。队伍里还有文档之外的成员：clang-format 管 C++ 源码的排版，trailing-whitespace 与 end-of-file-fixer 清行尾与文件尾，check-added-large-files 拦超过 1500KB 的新文件，check-yaml 查 `.github/` 下 YAML 的语法。`pnpm hooks:install` 装一次，这一队人马在您每次提交时挨个跑。

《GitHub Actions 基础》[basics]立过“两圈都转”的说法：本地圈快，是作者自己的反馈。CI 圈是全员的底线，谁没跑本地圈，它兜住。这一环里两圈的分工看得更具体：markdownlint 与 frontmatter 校验住进了 pre-commit，提交时自动跑，本地圈不靠您的记性。check_quality.py 本地自愿、CI 强制，全仓库的质量底线由 CI 保证。您给自己工程搭质量环时照这个思路分：便宜的检查让本地圈多跑，全员必须过的底线交给 CI。

本地过了，CI 还挂，投稿的人常遇上。最常见的原因只有一个：check_quality.py 不在 pre-commit 的队伍里，本地没跑它，CI 替您跑了，断链、超标图片、名单外的标签，到 CI 才现形。把上面 tip 里的两条命令养成习惯，这类叉在本地就消化了。

挂红之后怎么修，咱们按报法对号：markdownlint 的报错带着行号与规则编号，到文档里看一眼要求就能改。断链报的是文件与行，链接指向的文件改了名，把链接跟上新名字就好。图片超标，压一压体积再提交。reading_time 偏差大，跑一次带 `--fix` 的 check_quality.py，字段自动改准。每类报错都带着位置，修起来不用猜。

三份检查彼此不等待，lint.yml 里两个 job 并行，三份 workflow 又各按各的触发跑，谁快谁慢看各家的活。落在 PR 页上，就是几个状态各转各的，咱们等齐了再做判断，这个并行关系第 1 篇讲过。

环上没有一步靠记性：检查靠事件触发，发布靠合入触发，修靠日志指路。第 5 章留下的缺口，本地 hook 管不了别人，到这一环算补上了，咱们过的是同一套检查，站点上出现的内容都是过完检查的，您投的稿也在里面。

### 把环搬回自己工程

环的形状能搬，搬法咱们排一排。起步照 lint.yml 的骨架抄一份最轻的：一个 job，checkout 加一条 run，跑您工程里现成的检查命令，PR 一开它就跟着跑。

检查多了以后按 paths 分家，咱们照 build-examples.yml 与 content-quality.yml 的写法收名单，文档的改动归文档的检查，代码的归代码的，互不空转。

有发布的活就照 deploy.yml 的形状收紧：触发只写 push 到 main，排队控制加一行 concurrency，发布永远比验证谨慎，您照第 2 篇的对照来摆。

跑起来之后再回头对照本仓库的六份，哪些过滤收得更细、哪些检查加得更多，各有各的工程背景。形状是通用的，名单是您自己的，按工程的需要掂量着增减。

## 第 6 章到这里

四篇收拢。第 1 篇立骨架，workflow 的目录、触发、job 与步骤，读完能写出第一份文件。第 2 篇读案例，六份真实 workflow 的组织方式，paths、needs、if、矩阵这些设计判断都在里面。第 3 篇讲发布，合入 main 之后的持续发布与版本化发布，tag 的实践也归它。您读的第 4 篇把投稿内容怎么被把关收进环里。整章的落点在一处：检查与发布都住在仓库里，跟代码同进同退，不靠哪一位的记性。

再往后，卷七按规划进实践话题：配置文件与日志，拿真实的库把这一卷攒下的工具串起来用。篇目写成什么样，写好了就位，[章首页][ch06-index]挂着清单，咱们到时候接着走。投稿者视角的速查表也备了一份，社区板块的[投稿指南][cookbook]里，两层检查各查什么、本机想提前跑用哪条命令，表上都列着。

## 配套示例

本篇没有新增示例，教材就是仓库自己的文件。咱们把六份 workflows 各交待一句，行数从原文件数出：

- lint.yml，46 行，markdownlint 加 frontmatter 校验，排版与元数据两层把关。
- content-quality.yml，33 行，跑七个检查器的那份 workflow，全文本篇贴过。
- build-check.yml，54 行，站点构建验证，文档改动的 PR 也跑它。
- build-examples.yml，246 行，示例四线编译，paths 把纯文档的改动挡在外面。
- deploy.yml，82 行，推 main 即发布，环的收尾一步。
- pdf.yml，700 行，PDF 排版，要标签或手动带参数才动，跟日常投稿离得最远。

练手留一个：在您自己的工程里配一份最小质量环，markdownlint 加一个 PR 触发的 workflow，然后故意提交一个指向不存在文件的链接，看看检查怎么挂红、日志怎么指路。本仓库的三条检查命令都能搬到您的工程里复用，配置与脚本照仓库的样子放就行。您也可以把 content-quality.yml 整份搬进自己的工程，paths 改成自己的文档目录，check_quality.py 与标签数据照仓库的样子放，一套质量检查就绪。

## 关于输出可复现

事实口径咱们交代清楚。贴进正文的 YAML 来自 `.github/workflows/content-quality.yml`，33 行，逐字一致。`documents/.markdownlint.json`，29 行，也逐字一致，行数都从原文件数出。检查器名单、各自报 error 还是 warning、外链检查默认不跑、warning 也算失败，这几件事出自 scripts/check_quality.py 原文件，603 行，2026-12-01 扫描。tags 单一数据源的说法出自 scripts/tags.py 的模块注释，pre-commit 的名单出自`.github/.pre-commit-config.yaml`。

运行层没有实测：咱们连不上 GitHub 的 runner，content-quality 在真实 PR 上的运行过程、markdownlint action 的输出样式、外链检查的耗时，咱们都没有跑过，正文不以运行结果为事实。markdownlint 各条规则的具体行为出自官方文档，本地没有逐条开关做对照实验。发布链的细节归《版本管理与发布》[release]，本篇只回指。

工具的口径咱们也交代一句：markdownlint 与 markdownlint-cli2 是两个工具，正文只断言它们读同一份 `documents/.markdownlint.json`、规则编号同一套，各自版本的行为没有实测。check_quality.py 的行为断言以 2026-12-01 的源码为准，脚本更新之后，以新源码为准。

## 参考资料

- [GitHub Actions 官方文档][actions-docs]，触发事件与 workflow 结构的总入口。
- [Workflow 语法参考][actions-syntax]，on 与 paths 过滤的条目。
- [markdownlint][markdownlint-docs]，规则集的总仓库，每条规则有编号与说明。
- [markdownlint 规则列表][markdownlint-rules]，`documents/.markdownlint.json` 里每个 MD 编号的出处。
- [markdownlint-cli2-action][mlc2-action]，lint.yml 引用的官方 action。
- [markdownlint-cli2][mlc2]，CI 用的另一个命令行工具，规则编号与配置格式跟 markdownlint 一脉相承。
- [投稿指南][cookbook]，社区板块的两层检查速查表，投稿者视角写的。

[basics]: 01-github-actions-basics.md
[cases]: 02-workflow-case-study.md
[release]: 03-versioning-and-release.md
[format]: ../chapter05-code-quality/03-format-and-automation.md
[ch06-index]: index.md
[cookbook]: ../../community/dev/03-contribution-cookbook.md
[actions-docs]: https://docs.github.com/en/actions
[actions-syntax]: https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-syntax
[markdownlint-docs]: https://github.com/DavidAnson/markdownlint
[markdownlint-rules]: https://github.com/DavidAnson/markdownlint/blob/main/doc/Rules.md
[mlc2-action]: https://github.com/DavidAnson/markdownlint-cli2-action
[mlc2]: https://github.com/DavidAnson/markdownlint-cli2
