---
title: "GitHub Actions 基础"
description: "第 5 章的三样检查全靠手动跑：GitHub Actions 把检查绑到 push 与 PR 事件上自动执行，workflow 文件放 .github/workflows/ 目录，on 定触发，jobs 与 steps 组织工作，uses 引用现成 action，run 跑 shell 命令，六份真实 workflow 加一份最小示例做教材"
chapter: 7
order: 1
tags:
  - host
  - cpp-modern
  - intermediate
  - 实战
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 20
prerequisites:
  - "vol7 ch05 01: 静态分析"
  - "vol7 ch05 02: Sanitizer"
  - "vol7 ch05 03: 格式化与自动化"
related:
  - "静态分析"
  - "Sanitizer"
  - "格式化与自动化"
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# GitHub Actions 基础

上一篇[《格式化与自动化》][prev]把本地的链路走完了：配置定排版，dry-run 出退出码，hook 拿退出码拦提交。缺口当时也摆在咱们眼前，hook 住在 `.git/hooks/` 里，`.git` 不进版本库，clone 不把它带过来，每人得自己装一遍，谁不装，谁的提交就绕过了检查。全员都要过的那一层，方向记的就是 CI。

这一篇补的就是 CI，咱们用的工具叫 GitHub Actions，GitHub 内置的服务，不用自己架服务器：仓库里放一份 YAML 文件，写明什么事件触发、跑哪些命令，推上去就生效。往后提交一推、PR（Pull Request，合并请求）一开，检查自动跟着跑，您不用再靠记性。

持续集成（CI）是这类实践的名字，咱们展开一句：团队把代码频繁合进主干，每次合并都自动构建、自动验证，问题当天暴露，不攒到发布前夜。GitHub Actions 把这件事做成了内置服务，配置跟代码住同一个仓库，`.github/workflows/` 目录下一份 YAML 管一条流水线。

workflow 这个词咱们照社区习惯不翻，指的就是放进 `.github/workflows/` 的一份自动化流程文件，YAML 写成。下文说 workflow、说流水线，指的都是它。

章名里的 CD 说的是持续交付与持续部署：构建验证之外，把构建好的产物发布出去。CI 与 CD 常连着写，仓库里的 deploy.yml 就是 CD 那一段的活，推到 main 就构建并发布，读到它的时候您已经有底了。

教材就用仓库自己的，咱们把家底亮出来。`frontmatter` 是每篇 Markdown 开头两道三横线之间包着的元数据，后面会见到检查它的步骤。`.github/workflows/` 下躺着六份真实在用的 workflow，短的 33 行，长的 700 行，文档 lint、frontmatter 校验、文档质量检查、站点构建、C++ 示例编译、站点发布、PDF 排版，全在里面跑。教学用的最小示例叫 hello.yml，20 行，放在 `code/examples/vol7/ci/minimal/`，从零写 workflow 用它开头。

读完这一篇，您能看懂仓库六份 workflow 的配置，能写出自己的第一份 workflow，语法去哪查也知道去处。矩阵构建（一次配置铺开多种环境组合跑）、自托管 runner（用自己的机器当运行机）、计费与限额这类进阶话题，本篇不展开。

## 检查不能靠记性

第 5 章三篇凑齐的三样检查，[《静态分析》][analysis]查写法层的悬空、漏 `override`、白花的拷贝，[《Sanitizer》][sanitizer]查运行时的越界与溢出，[《格式化与自动化》][prev]查排版齐不齐。命令全是您自己敲，跑不跑、什么时候跑，看的是记性。

记性靠不住，咱们在格式化那一篇见识过补救的办法：git hook 替您记得，提交落定之前自动把关。hook 的局限也在同一篇里摆过，它是自愿的保险，管得了自己，管不了别人，全员都过一遍的需求，本地这一层满足不了。

CI 补的就是这一段，它把检查绑到代码事件上：咱们把提交推到远端，或者 PR 开出来，GitHub 收到事件，自动把仓库里写好的检查跑一遍，结果挂在 PR 上，全仓库的人都看得见。检查从“某人记得跑”变成“事件到了就跑”，记性这个变量就从流程里去掉了。

结果挂在 PR 上，这件事比“跑了”更值钱。您评审时打开 PR 就看得见每轮检查的状态，不用在聊天里问一句“跑过没有”。挂了的，作者收到的是同一条记录里的现场，哪一步失败、日志停在哪，都在。第 4 章的测试也是 CI 的常客，咱们一样可以把它写成步骤挂进去。

本地跑与 CI 跑各有各的用处。本地跑反馈最快，命令敲完几秒就有答案。CI 跑是全员兜底，谁忘了本地跑，PR 上的检查照样把关。两圈都转，检查才算完整，本篇之后您手里就是这两圈。

事件是哪几样，咱们数仓库六份用到的，就三种：push，提交推到某个分支。pull_request，PR 开出来或者更新。workflow_dispatch，人工在页面上点按钮手动触发。别的触发方式（定时任务、Release 发布）官方文档里都有，本篇跟着仓库用到过的讲。

GitHub Actions 这边咱们交代两句身份。它是 GitHub 自家的服务，配置跟代码住同一个仓库：workflow 文件放进 `.github/workflows/` 目录，YAML 格式，推上去就生效，不用到别的平台注册配置。跑的时候 GitHub 分出一台 Ubuntu 虚拟机，把仓库检出来，按文件写的步骤执行，跑完把结果记在对应的提交或 PR 上。

载体咱们也交代清楚。六份真实 workflow 是本篇的活教材，例子都从它们身上取。hello.yml 是教学用的最小版，六份加上它，下文从最有代表性的一份读起，再铺开到其余几份。

## workflow 的三段骨架

咱们从最顺手入门的一份真实 workflow 读起。lint.yml，46 行，管文档的 markdownlint 和 frontmatter 校验，PR 指向 main 时触发。整份贴出来，跟仓库里的文件逐字一致，您手边可以开着原文件对照：

```yaml
# Documentation Lint Workflow
# Runs markdown linting and frontmatter validation on PRs

name: Lint Documentation

on:
  pull_request:
    branches: [main]

jobs:
  markdown-lint:
    name: Markdown Lint
    runs-on: ubuntu-latest

    steps:
      - name: Checkout repository
        uses: actions/checkout@v4

      - name: Run markdownlint
        uses: DavidAnson/markdownlint-cli2-action@v17
        with:
          config: 'documents/.markdownlint.json'
          globs: |
            documents/**/*.md
            !documents/**/index.md

  validate-frontmatter:
    name: Validate Frontmatter
    runs-on: ubuntu-latest

    steps:
      - name: Checkout repository
        uses: actions/checkout@v4

      - name: Set up Python
        uses: actions/setup-python@v5
        with:
          python-version: '3.11'

      - name: Install dependencies
        run: |
          pip install pyyaml

      - name: Validate frontmatter
        run: |
          python scripts/validate_frontmatter.py
```

骨架从上往下三段，咱们一段一段念。头一段 `name: Lint Documentation`，给 workflow 起名字，Actions 页签的列表里显示的就是它。名字底下的两行 `#` 注释写给人看，机器不读。

第二段 `on:`，触发条件都归它管。这里写的是 pull_request 事件，`branches: [main]` 是过滤条件，读法是：PR 的目标分支是 main 才触发。您开一个指向 main 的 PR，它就跑，PR 指向别的分支，它不跑。branches 过滤的是目标分支，来源分支叫什么它不管，这一点容易读反，留意一下。

`on:` 的结构咱们把层级念一遍：on 底下缩进一层是事件名，pull_request。事件名底下再缩进一层是过滤项，branches。YAML 的缩进就是从属关系，branches 是 pull_request 的子项，不写在别的名下。读别人的 workflow，顺着缩进认从属，一段一段看下来不会乱。

第三段 `jobs:`，干活的都归它管，咱们把两个 job 认一遍。一个叫 markdown-lint，一个叫 validate-frontmatter。job 是一个独立的工作单元，GitHub 给每个 job 分一台干净的机器，从检出代码开始跑，两个 job 默认并行，互不等待。

job 各自带 `name`，显示名在 YAML 里都写着，一个叫 Markdown Lint，一个叫 Validate Frontmatter。id 与 name 的分工咱们摆一下：id 写在配置里、被别处引用，name 给人看。job 不写 name 也合法，显示时就退回用 id，hello.yml 里就是这么写的。

`runs-on: ubuntu-latest` 写在 job 上，选机器。ubuntu-latest 是 GitHub 提供的一台 Ubuntu 虚拟机，官方叫 runner，指个名字机器就到位，硬件和系统都不用您准备。两个 job 各自分到机器，各跑各的步骤，一个失败不牵连另一个。

job 底下是 `steps`，一步接一步执行。步骤有两种形态，lint.yml 里正好都齐，咱们各看一处：`uses` 引用现成的 action，`run` 直接在机器的 shell 里执行命令。

markdown-lint 这个 job 咱们跟着走一遍，两步。头一步 `uses: actions/checkout@v4`，把仓库代码检出来，workflow 开跑时机器是空的，代码得自己拉。第二步 `uses: DavidAnson/markdownlint-cli2-action@v17`，跑 markdownlint，`with:` 后面是递给 action 的参数：config 指到`documents/.markdownlint.json`，globs 写要检查的文件范围。globs 的值带着一个竖线，竖线在 YAML 里表示多行文本，缩进的几行原样拼成一个值，documents 下的 markdown 都算，index.md 排除在外。

validate-frontmatter 这个 job 咱们数一下，四步：checkout 检出代码，`actions/setup-python@v5` 装好 Python 3.11，`run:` 里两行 shell，装 pyyaml，再跑 `python scripts/validate_frontmatter.py`。这个脚本就是仓库自带的 frontmatter 校验，往本仓库投稿时的 PR 检查跑的就是它，原样搬上了云端。

两种步骤形态的分工咱们再摆一遍。`uses` 是引用别人写好的动作，检出代码、装语言环境这类通用活，GitHub 官方和社区都做成了 action，拿名字引用就行。`run` 是自己写命令，仓库自己的脚本、自己的构建命令，shell 能跑的它都能跑。`@v4`、`@v17` 是版本号，把引用固定在某个版本上，上游升级的时候，您不跟着升，行为就不会变。

步骤数没有上限，咱们按需增减。lint.yml 的 markdown-lint job 走两步，build-check.yml 走到九步，一件活一个步骤是最顺手的粒度，名字与活对得上，跑挂了咱们从步骤名就能定位是哪一件出的事。

触发方式到 lint.yml 为止只见了一种，另外几份把剩下的两类补齐。仓库六份的触发条件咱们列在下面，行数也从原文件数出来，您拿它当六份文件的地图：

- build-check.yml（Build Check）：pull_request 指向 main，54 行。
- build-examples.yml（Build Examples）：workflow_dispatch 手动，加 pull_request 与 push，两类都带 paths 过滤，246 行。
- content-quality.yml（Content Quality）：pull_request 带 paths 过滤，33 行。
- deploy.yml（Deploy VitePress）：push 到 main，加 workflow_dispatch，82 行。
- lint.yml（Lint Documentation）：pull_request 指向 main，46 行。
- pdf.yml（Build PDF books）：pull_request 指向 main 且带 labeled 过滤（PR 被打上标签才触发），加 workflow_dispatch，700 行。

六份加起来 1161 行。看着不少，骨架您已经见过，剩下的都是同一段结构换着内容填，读完这一篇您再回头看，1161 行里没有读不了的部分。

`.github/workflows/` 里几份文件并存，互不干扰，各按各的 on 触发。您开一个 PR，lint 与 build-check 的检查同时挂上来，就是这个并存关系在工作，文件多不代表一次全跑，跑哪几份由事件与过滤条件说了算。

push 触发的写法咱们看 deploy.yml，`on:` 摘出来：

```yaml
on:
  push:
    branches:
      - main
  workflow_dispatch:
```

`push.branches` 写成列表式的 `- main`，提交合进 main 就触发，站点的构建发布跟着代码走。workflow_dispatch 挂在旁边，不推代码也能手动补跑，动作在仓库页面的 Actions 页签里完成，带 workflow_dispatch 的 workflow 旁边有运行按钮，咱们选一下、点一下就跑。

workflow_dispatch 还支持让手动触发时填参数，比如指定跑哪一个目标。写法归官方语法页管，仓库文件里有用到的地方，本篇不展开，您知道按钮之外还有参数就行。

paths 过滤是另一层筛选，咱们拿 content-quality.yml 看，`on:` 摘出来：

```yaml
on:
  pull_request:
    paths:
      - 'documents/**/*.md'
      - 'scripts/check_quality.py'
      - 'scripts/tags.py'
      - 'scripts/tags.json'
      - '.github/workflows/content-quality.yml'
```

paths 下面列了一组路径模式，改动不落在这组路径上，workflow 就不触发。文档质量检查只关心 documents 下的 markdown、它自己的检查脚本和标签数据，外加 workflow 文件本身。您改一页文档，它跑。改 C++ 示例代码，它一个字不动，接手的是 build-examples.yml。各管各的范围，机器不空转。

paths 里写的是 glob 通配模式，咱们把写法念一下：`documents/**/*.md` 指到 documents 下任意深度的 markdown 文件，前缀加感叹号是否定，把匹配的文件从范围里去掉。模式怎么组合，官方语法页有完整条目，常用场景您照仓库这几份的写法就能覆盖。

一份 workflow 的 `on` 里可以并存多种事件，build-examples.yml 把 workflow_dispatch、pull_request、push 三类写进同一个 on，谁来了都触发，paths 各自跟着事件走。触发条件写多细，是配置时的一件要紧事：全仓库任何改动都跑，检查最全，机器时间也花得最多。paths 收窄了，只在该查的改动上花时间。六份文件各自按关心范围收放，咱们写自己的 workflow 时照这个思路掂量。

写完不跑是常见情形，咱们按顺序排查：目录对不对，`.github/workflows/` 一个字都不能差。on 的条件对不对，push 的分支、PR 的目标分支跟写的是不是同一个。后缀认不认，`.yml` 与 `.yaml` 之外的扩展名 GitHub 不当 workflow 读。三样都对还不跑，推一个空提交试触发，还不动就把 YAML 的缩进逐层对一遍。

::: warning 目录写错，不生效
GitHub 只认 `.github/workflows/` 这个目录。文件放到仓库根、放到少一个点号的 `github/workflows/`，都不会有报错，workflow 就是不生效。咱们写完核对完整路径再推，目录名与文件名的拼写各过一遍，推完您在 Actions 页签里能看到它，才算到位。
:::

::: tip 缩进用空格
YAML 的层级靠缩进表达，缩进必须用空格，Tab 不行。您粘贴示例之后把缩进过一遍眼睛，两格还是四格不重要，同一层对齐才重要。层级错一行，整个文件都读不出来，workflow 就挂在那不跑。
:::

## 最小示例：从零写一份

骨架认完了，咱们从零写一份。示例 hello.yml 在 `code/examples/vol7/ci/minimal/` 下，20 行，三段骨架每一段都占着位置。整份贴出来，跟示例逐字一致：

```yaml
name: Hello CI

on:
  push:
    branches: [main]
  pull_request:

jobs:
  greet:
    runs-on: ubuntu-latest
    steps:
      - name: Checkout
        uses: actions/checkout@v4
      - name: Say hello
        run: echo "hello from CI"
      - name: Show context
        run: |
          echo "event: ${{ github.event_name }}"
          echo "ref: ${{ github.ref }}"
          echo "commit: ${{ github.sha }}"
```

头一段 `name: Hello CI`，名字随您起，跟文件名没有绑定，文件叫 hello.yml、name 写别的，照样跑。文件名也不挑，`.yml` 和 `.yaml` 两个后缀都认，放对目录就行。

`on:` 下面并存两类触发，咱们挨个念。`push.branches` 写着 `[main]`，提交推到 main 就跑。`pull_request` 后头什么过滤都不带，任何 PR 都触发，不限目标分支。跟 lint.yml 对照着看正好是一对，lint.yml 的 pull_request 限定目标 main，hello.yml 的不限定，收多宽，配置里您自己定。

`jobs:` 下面一个 job，名叫 greet，名字也是随起的。`runs-on: ubuntu-latest` 选 GitHub 的 Ubuntu 机器。三个步骤咱们挨个过：头一步 `uses: actions/checkout@v4` 检出代码。第二步 `run: echo "hello from CI"`，单行命令，shell 里执行。第三步还是 `run`，写成多行，竖线后面缩进的三行 echo 挨个执行。

第三步的 `${{ }}` 是表达式语法，两对花括号包起来，读运行时的上下文，咱们把三个变量念一遍。`github.event_name` 是这次由什么事件触发，push 进来就是 push，PR 进来就是 pull_request。`github.ref` 是分支或引用的名字，`github.sha` 是这次运行对应的提交哈希。三个值打出来，一次运行由什么触发、在哪个引用、哪个提交上，您一眼见底。

`${{ }}` 不是 shell 的一部分，GitHub 在步骤执行之前把表达式替换成值，shell 收到的已经是替换完的文本。所以表达式可以写在引号里、写在多行 run 的任意一行，咱们不用担心它跟 echo 之类的命令互相干扰。

上下文不止这三样，github、runner、secrets 等组的完整清单在官方语法页里列着，咱们用到哪样查哪样。hello.yml 挑的三样是最常用的入门组，您读别人的 workflow 时，看见 `${{ }}` 就去清单里对名字，多数都能对上。

多行 `run` 的脾气咱们也交代一句：多行按顺序执行，前一行失败，后一行不再执行，job 跟着失败。您想让每行都跑完再判胜负，那是脚本写法的事，workflow 这一层认的就是顺序加退出码。

拿 hello.yml 当模板，改成您自己的检查只要动 `run` 步骤：把 echo 换成要跑的命令，触发的分支按工程收放，一份能跑的 workflow 就成了。

练手不妨走一步：给 hello.yml 加第二个 job，把 hello.yml 里的 echo 拆到两个 job 里各跑几行，推送之后页签里两个 job 并排，多 job 的样子您就亲眼见过了。改坏了也不怕，检查挂红，改回来再推就是。

落点在这里：您把 hello.yml 放进工程的 `.github/workflows/` 目录，推上 GitHub，下一次 push 到 main 或开 PR 时它就自动跑，本机什么都不用安装。跑没跑、跑到哪一步、打了什么输出，仓库的 Actions 页签里有完整记录，本机只看得见 YAML，运行是 GitHub 那边的事。

## 仓库的真实 workflow 怎么读

hello.yml 20 行就能跑，真实的 workflow 也还是同一段骨架，差别在步骤多、环境齐。咱们拿 build-check.yml 看，54 行，PR 指向 main 触发，管整个站点的构建验证，站点编不过，PR 上的检查就是失败状态。整份贴出来，跟仓库逐字一致：

```yaml
name: Build Check

on:
  pull_request:
    branches: [main]

jobs:
  build:
    runs-on: ubuntu-latest

    steps:
      - name: Checkout
        uses: actions/checkout@v4
        with:
          fetch-depth: 0

      - name: Setup pnpm
        uses: pnpm/action-setup@v4

      - name: Setup Node.js
        uses: actions/setup-node@v4
        with:
          node-version: '22'
          cache: pnpm

      - name: Setup Python
        uses: actions/setup-python@v5
        with:
          python-version: '3.12'

      - name: Create Python virtual environment
        run: python -m venv .venv

      - name: Install dependencies
        run: pnpm install --frozen-lockfile

      - name: Test build cache
        run: pnpm test:build-cache

      - name: Restore build cache
        uses: actions/cache@v4
        with:
          path: site/.vitepress/.build-cache
          # 按提交归档,历史变化但文件内容相同时也能保存新的 manifest。
          # build.ts 再按逐卷指纹判定复用;与 deploy.yml 使用相同规则。
          key: vitepress-build-v2-${{ runner.os }}-${{ github.sha }}
          restore-keys: |
            vitepress-build-v2-${{ runner.os }}-

      - name: Build
        run: pnpm build
        env:
          NODE_OPTIONS: --max-old-space-size=6144
          BUILD_CONCURRENCY: 8
```

骨架跟 hello.yml 一模一样：name、on、jobs，job 下 runs-on 加 steps。steps 从三步变成九步，咱们从上往下数：checkout 拉代码，pnpm（Node 生态的包管理器，站点工程靠它装依赖）、Node、Python 三个环境挨个装好，建 Python 虚拟环境，装依赖，测一遍构建缓存，恢复缓存，收尾 `pnpm build` 构建站点。整个读下来，就是一台空机器被一步步配成能构建这个站点的样子。

build-check.yml 的 job 没有 `name`，配置里它的名字是 build，显示时退回用 job 名，lint.yml 里两个 job 都写了 name 的样子您已经见过。name 与 id 的分工在两份文件里正好各演示了一半。

每个步骤都有 `name`，给人看的标签，配置里挨个写着。九步里 `uses` 引用了五样东西：actions/checkout、pnpm/action-setup、actions/setup-node、actions/setup-python、actions/cache，每一个都是 GitHub 上一个独立的仓库，README 和参数表就在仓库里，`with:` 后面写的参数，您都能在那边查到条目。checkout 几乎是每个 job 的头一步，代码没到机器上，后面的步骤一步都动不了。

`fetch-depth: 0` 是 checkout 的参数，含义本篇不展开，这里咱们立一条读真实 workflow 的通则：参数不背，您去 action 的文档页查，每个参数都有对应的条目。`uses` 引用名单里的五个 action，文档就是它们各自的仓库，顺着名字找过去就行。

环境三步的分工咱们也念一下。setup-node 和 setup-python 各装各的运行时，版本从 `with:` 递进去，Node 22、Python 3.12。建 venv 那一步是 `run` 形态，`python -m venv .venv` 在 CI 里原样跑，跑出的是跟本地工程同一套结构的虚拟环境，本地按同样命令建出来的 `.venv`，装的就是它建出来的那套结构。

setup-node 的参数里有一项 `cache: pnpm`，装运行时的 action 顺手把依赖缓存也管了。action 的能力都写在各自的 README 参数表里，您找 action 的时候把参数表过一眼，常有能少写好几个步骤的发现。

缓存步骤的读法特殊一点，咱们慢慢看。引文注释里的 `build.ts` 是仓库构建站点的脚本。actions/cache 管缓存，key 是这次存取的钥匙，restore-keys 是前缀匹配的兜底，命中了就复用上一次的缓存，没命中也不耽误构建。缓存怎么起名、什么时候存取，是它文档里的事，本篇只认位置：恢复放构建之前，构建放收尾，顺序摆对了缓存才有意义。

restore-keys 的值也带着竖线，多行文本的写法跟 lint.yml 里 globs 的是同一种。YAML 的这套语法认过一次，往后在别的文件里见到就不再陌生，咱们读六份文件，积累的就是这类可以搬走的认识。

收尾的 Build 是 `run` 形态，`env:` 给步骤递环境变量，NODE_OPTIONS 和 BUILD_CONCURRENCY 两项，构建命令运行时读得到。环境变量写在步骤上，只影响这一步，写法上它跟 `run:` 平级，缩进都在步骤名底下，您对照 YAML 就能看见。

回头再看 lint.yml 的两个 job，多 job 的事到这一段就齐了：一个 workflow 可以有多个 job，各自独立跑，markdown-lint 不等 frontmatter 校验，反过来也一样，谁挂了结果各记各的。build-examples.yml 走得更远，四个 job 四条构建线，咱们数一下：host 的 Ubuntu 一条，MSVC 与 mingw 两条 Windows 线，STM32 交叉编译一条，同一次触发四条线一起开跑。

四个 job 的名字咱们也报一下：build-host、build-host-msvc、build-host-mingw、build-stm32，进文件就能看到。哪条线挂了，失败记在哪条线的名下，互不混，跨平台工程在 CI 里分线把守，靠的就是多 job。

runs-on 到这里也见了两个答案，咱们摆在一起：ubuntu-latest 管 Linux，windows-latest 管 Windows，两条 Windows 线的 `runs-on` 写的就是 windows-latest。GitHub 提供的机器按标签选用，别的系统标签文档里列着，仓库六份用到的，就是 ubuntu-latest 与 windows-latest。

六份文件的触发分布有一层道理可看：验证类的挂在 PR 上，代码没合进去就拦住。发布类的挂在 push 到 main 上，代码进主干才发布。手动按钮两类都给，补跑用。您配置自己的 workflow 时按职责选触发，跟仓库六份的分布是一个思路。

剩下两份本篇不展开内容，存在与用途咱们报一下：deploy.yml 82 行，推 main 构建并发布站点，走的是 GitHub Pages。pdf.yml 700 行，六份里最长，把各卷教程排版成 PDF。两份的触发条件上面的地图里都有，您照本篇的读法自己过，读不懂的地方回正文找对应的段落。

真实 workflow 的读法，就是咱们这一路走过来的顺序：从 `on` 看它何时跑，从 `jobs` 看它分几件事，每个 job 看 `runs-on` 与 `steps`，步骤分 `uses` 与 `run`，参数跟着 `with:` 与 `env:` 走，拿不准的进 action 的文档。开源项目的 CI 多半就是几份这样的文件，您照这套路数挨个过，结构上不会有读不懂的。仓库六份您都过完，再看任何一个 GitHub 开源项目的 CI 配置，骨架里都没有新东西了。

固化的主线咱们也接上一笔。编译档位固化在 CMakePresets.json，[第 1 章那一篇][presets]讲过。检查集固化在 `.clang-tidy`，排版固化在 `.clang-format`，都是第 5 章的事。CI 的 workflow 固化在 `.github/workflows/`，是这一篇。配置跟着仓库走、不跟着人的记性走，到 CI 这里整条链收拢完成，全员跑的是同一份文件。

## secrets 与敏感信息

六份里的 deploy.yml 管发布，推到 main 触发，把构建好的站点发到 GitHub Pages。发布这一类动作要碰到仓库外面的资源，得有凭据撑腰，deploy.yml 具体怎么接的，本篇不展开，文件就在 `.github/workflows/deploy.yml`，您想读随时能读。

要交代的是凭据放哪，咱们把道理摆一摆。token、密钥这类敏感信息不写进 YAML：YAML 进版本库，全员可见，进了历史还删不干净，写进去就等于公开。GitHub 给的存放处是仓库设置里的 Secrets（Settings 底下的 Secrets and variables，Actions 那一组），存进去之后，workflow 里用 <code v-pre>&#36;{{ secrets.名字 }}</code> 引用，运行时 GitHub 把值交给步骤，YAML 源文件里始终只有名字，没有值。

<code v-pre>&#36;{{ secrets.名字 }}</code> 跟 hello.yml 里的 <code v-pre>&#36;{{ github.sha }}</code> 是同一套表达式语法，读的都是上下文，secrets 这一组读的是设置里存好的值。原则合上了：能公开的写 YAML，不能公开的进 Secrets，workflow 里只写名字。往后您写的 workflow 要部署、要发 Release、要往别处推东西，凭据都从 Secrets 里取。

Secrets 的用处不限于发布，第三方服务的 token、打包签名的密钥，凡是不想进版本库的值，您都从 Secrets 走，引用写法都一样。

名字的写法咱们补一句：全大写加下划线是常见习惯，跟环境变量的起名一致。引用时名字拼错不会报错，运行时拿到的是空值，程序因为少了配置出怪事的时候，您回头核对名字拼写。

## 把检查搬上云端

回到第 5 章留的缺口。三样检查进 workflow 的形态，这一篇的零件咱们已经凑齐了：触发写 pull_request，步骤写 run，命令就是本地跑过的那几条。退出码非零，步骤失败，job 跟着失败，PR 上的检查就是失败状态。格式化那一篇把“没格式化”变成退出码 1，本地的那套机制到了 CI 里原样能用。

clang-tidy 的口径[《静态分析》][analysis]那一篇交代过，它报的是警告，构建照常往下走。要在 CI 里拦下来，得让它按非零退出码收场，警告升级的开关归它自己的文档管，咱们配置进 workflow 之前在本地验一遍，确认拦得住，也确认不误伤。Sanitizer 同理，编译开关开上，跑测试的步骤里错就现形，退出码非零，检查就失败。

Sanitizer 与覆盖率接进 CI 的完整做法，归后面篇目，按规划更新，咱们把方向记着就行，[章首页][ch06-index]上列着本章的篇目。

动手的路子照 hello.yml 走，您在工程里建 `.github/workflows/`，放一份自己的 workflow，推上去，Actions 页签里看它转起来。跑顺了再往里加步骤，把第 5 章的三样检查一样一样搬进去。CI 配置跟着仓库，改它走评审，配错一次全员的提交一起挂，所以咱们小步走，每改一步都让一次真实的运行来验收。

这件事您可能已经亲历过：您往本教程投一篇稿，PR 上自动跑的就是这套检查，markdownlint、frontmatter 校验、文档质量检查，改动碰上 C++ 示例还会触发四条构建线的示例编译。仓库的六份文件不只是教材，也是每篇稿子实际过的关卡。

## 关于输出可复现

这一篇的事实口径跟前面几篇不一样，咱们交代清楚：正文贴的 YAML 全部来自仓库 `.github/workflows/` 原文件与 `code/examples/vol7/ci/minimal/hello.yml`，逐字一致，行数与触发条件也从原文件数出来、摘出来。没有贴任何运行输出，因为咱们的写作环境连不上 GitHub 的 runner，job 的真实运行（输出什么、页签显示什么）没有实测，正文不以运行结果为事实。

行数与清单的口径也交代一句：46 行、54 行这类数字来自仓库原文件，您用编辑器打开能对上。触发条件的地图是转述，原文只摘了 deploy.yml 与 content-quality.yml 的 on 段，lint.yml 全文贴过，其余几份您到原文件里对。

语法层的断言，目录约定、触发过滤、uses 与 run 的分工、表达式与 secrets 的引用，出自 GitHub Actions 官方文档的公共部分，出处收在文末参考资料。您照 hello.yml 动手时，行为以您仓库 Actions 页里的实际运行为准。

## 配套示例

示例在 `code/examples/vol7/ci/minimal/` 下，两份文件：hello.yml 是正文整份贴过的最小 workflow，README.md 交代它的触发与用法。您想动手，把它复制进自己工程的 `.github/workflows/` 就能起步，改 `run` 步骤换上自己的命令。

练习留两个，都在您自己的工程里做，不用动本仓库的文件：把 hello.yml 的 echo 步骤换成一条真正的检查命令，跑通它。给 on 的 pull_request 加上 branches 过滤，限定目标分支，前后各开一个 PR 对照触发行为的变化。

真实教材是仓库自己的 `.github/workflows/`，六份都在：lint.yml 与 build-check.yml 正文贴过全文，content-quality.yml 与 deploy.yml 摘过触发段，build-examples.yml 与 pdf.yml 报了存在与用途。您按本篇的读法把剩下四份过一遍，正好当练习。

## 参考资料

- [GitHub Actions 官方文档][actions-docs]，workflow 的目录约定、触发事件、jobs 与 steps 的组织，出自这里。
- [Workflow 语法参考][actions-syntax]，name、on、jobs、runs-on、uses、run 每个字段的条目都在这一页。
- [触发事件列表][actions-events]，push、pull_request、workflow_dispatch 与其余事件的条件写法。
- [在 Actions 中使用 secrets][actions-secrets]，Secrets 的存放位置与 <code v-pre>&#36;{{ secrets.名字 }}</code> 的引用写法。

[prev]: ../chapter05-code-quality/03-format-and-automation.md
[analysis]: ../chapter05-code-quality/01-static-analysis.md
[sanitizer]: ../chapter05-code-quality/02-sanitizer.md
[presets]: ../chapter01-cmake-fundamentals/04-cmake-presets.md
[ch06-index]: index.md
[actions-docs]: https://docs.github.com/en/actions
[actions-syntax]: https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-syntax
[actions-events]: https://docs.github.com/en/actions/reference/workflows-and-actions/events-that-trigger-workflows
[actions-secrets]: https://docs.github.com/en/actions/how-tos/write-workflows/choose-what-workflows-do/use-secrets
