---
title: "以本仓库的 workflow 为案例"
description: "第 1 篇立完骨架，本篇拿仓库自己的 workflow 精读：build-examples.yml 用 paths 过滤与四个 job 铺出四条构建线，deploy.yml 把发布线的触发口收紧到 main，pdf.yml 用 plan、build、publish 三段依赖链接上动态矩阵，读完照这些模式设计自己工程的 CI"
chapter: 7
order: 2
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
  - "vol7 ch06 01: GitHub Actions 基础"
  - "vol7 ch05 03: 格式化与自动化"
  - "vol7 ch05 01: 静态分析"
related:
  - "GitHub Actions 基础"
  - "静态分析"
  - "Sanitizer"
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 以本仓库的 workflow 为案例

[《GitHub Actions 基础》][basics]把零件都交到您手里了：name、on、jobs 三段骨架，push、pull_request、workflow_dispatch 三类触发，runs-on 选机器，uses 与 run 两种步骤，表达式的读法，secrets 的去处。练手用的 hello.yml 您也见过整份。照着那篇的读法，仓库六份 workflow 您都能顺下来，会读已经不算门槛。

会看门道是另一回事。咱们拿到一份真实的 workflow，读懂每一行只是起步，设计上的判断藏在行与行之间：为什么四条构建线塞进同一个文件而不是拆成四份，为什么 paths 过滤在两个事件名下各写一遍，为什么发布单独占一份文件还只留一个触发口。这些问题逐行读答不出来，咱们要拿整份文件的组织方式，对着工程的需要掂量。本篇做的就是这件事，教材还是仓库自己的六份，深度从每一行是什么，推进到为什么这样组织。

深读选三份，咱们按出场顺序过。build-examples.yml，246 行，一个 workflow 铺出四条构建线，paths 过滤的省资源设计也在它身上。deploy.yml，82 行，发布线的完整形状。pdf.yml，700 行，六份里最长，plan、build、publish 三段依赖链与动态矩阵都在里面。lint.yml 与 content-quality.yml 第 1 篇已经贴过、讲过，本篇不重讲，到后面的六份总表里归位。build-check.yml 全文第 1 篇也贴过，deploy 的构建段跟它同源，咱们正好拿来对照。

六份合起来，在咱们眼前是一套按职责分工的方案，收拢成一句话：验证类挂 PR，发布类挂 push 到 main，重活挂手动加过滤。这句话现在念着抽象，等咱们把三份精读完，每个词都有实例撑着，回头看总表就有底气了。

## build-examples.yml：一个 workflow 铺四条构建线

咱们从触发设计看起。build-examples.yml 管的是全仓库 C++ 示例的编译验证，属于重活：四个 job，四台机器，跑起来不便宜。它的 on 写得比 lint.yml 挑剔得多，咱们摘出头段，原文件第 1 到 19 行，跟仓库逐字一致：

```yaml
# Build Examples Workflow
# Compiles all CMake projects under code/ to ensure code examples remain buildable
name: Build Examples

on:
  workflow_dispatch:
  pull_request:
    paths:
      - 'code/**'
      - 'scripts/build_examples.py'
      - '.github/workflows/build-examples.yml'
      - 'third_party/libestdx'
  push:
    branches: [main]
    paths:
      - 'code/**'
      - 'scripts/build_examples.py'
      - '.github/workflows/build-examples.yml'
      - 'third_party/libestdx'
```

paths 的列表有四个条目，咱们逐个对身份：

- code/** 罩住全部示例工程。
- scripts/build_examples.py 是构建脚本本身。
- build-examples.yml 自己也在名单上，配置改动同样触发。
- third_party/libestdx 是 STM32 子模块。

四条合起来的意思是：改动不落在示例代码、构建脚本、workflow 自己和那个子模块上，这个 workflow 一步都不动。您一天推十个纯文档的提交，它安静待着，机器时间留给别的检查。第 1 篇看 content-quality.yml 的 paths 时咱们说过各管各的范围，这里是另一半：文档的改动惊动文档的检查，代码的改动惊动代码的编译，两边互不串门。

再往细看，咱们发现 pull_request 与 push 名下，各带了一份一模一样的 paths。为什么要写两遍？paths 是挂在事件底下的，两个事件各自过滤各自的。pull_request 名下的守着合并前的关口，push 名下的守着 main，改动直接推到 main 不走 PR 的，也逃不过过滤。branches: [main] 只写在 push 名下，pull_request 没有限定目标分支，也就是说任何 PR 碰了这四类文件，不管指不指 main，四条构建线都会被请出来。收多宽是设计选择：lint.yml 只认指向 main 的 PR，这里放开，因为示例编译管的是代码本身能不能编，来源分支不影响结果。

workflow_dispatch 挂在最上面，给手动补跑留的口子，第 1 篇讲过它的用法，咱们这里不重复。

触发过去就是 jobs，四个 job 排开，咱们列个表认一认：

| job | runs-on | 管的线 |
|---|---|---|
| build-host | ubuntu-latest | host 线，Linux 构建 |
| build-host-msvc | windows-latest | MSVC 线，Windows |
| build-host-mingw | windows-latest | MinGW 线，Windows 上的 GCC |
| build-stm32 | ubuntu-latest | STM32 交叉编译线 |

同一次触发，四台机器一起开跑。Linux 与 STM32 交叉编译在 Ubuntu 机器上，两条 Windows 线各占一台 windows-latest。哪条线挂了，失败就记在哪条线的名下，互不混。第 1 篇报过它们的名字，咱们这里把 runs-on 也对上号。

四条线里 host 线最素，咱们把它整段摘出，原文件第 21 到 51 行，还是逐字：

```yaml
jobs:
  build-host:
    name: Host Examples
    runs-on: ubuntu-latest

    steps:
      - name: Checkout repository
        uses: actions/checkout@v4

      - name: Install build tools
        run: |
          sudo apt-get update
          sudo apt-get install -y cmake g++-14 ninja-build ccache
          sudo update-alternatives --install /usr/bin/g++ g++ /usr/bin/g++-14 100
          sudo update-alternatives --install /usr/bin/gcc gcc /usr/bin/gcc-14 100
          sudo update-alternatives --install /usr/bin/c++ c++ /usr/bin/g++-14 100
          sudo update-alternatives --install /usr/bin/cc cc /usr/bin/gcc-14 100

      - name: Cache ccache
        uses: actions/cache@v4
        with:
          path: ~/.cache/ccache
          key: ccache-host-${{ github.run_id }}
          restore-keys: |
            ccache-host-

      - name: Build host examples
        run: |
          export CCACHE_DIR="$HOME/.cache/ccache"
          mkdir -p "$CCACHE_DIR"
          python3 scripts/build_examples.py --host
```

四步的分工咱们顺着念。Checkout 检出代码，老朋友了。Install build tools 用 apt 装 cmake、g++-14、ninja-build、ccache，装完拿 update-alternatives 把 gcc、g++、cc、c++ 的默认指向都切到 14 号版本，构建用的编译器版本就在这里定下来。Cache ccache 把编译缓存存起来，key 里带着 github.run_id，每次运行生成新 key，restore-keys 用 ccache-host- 前缀兜底，命中的部分接着复用，主 key 加前缀兜底的形状您在 build-check.yml 里见过，key 的内容按用途各自设计：那边按提交，这边按运行。收尾的 Build host examples 只有三行：设缓存目录，建目录，跑 scripts/build_examples.py --host。

收尾那步咱们停一下。多数示例 job 的 workflow 里看不见示例工程的编译命令，编排的活整个交给了仓库里的构建脚本，CI 文件只管把环境配好、把脚本调起来。这是长 workflow 常见的手法：配置层保持薄，逻辑沉到脚本里，改构建逻辑不用碰 workflow，改 workflow 也不用懂构建细节。代价是调试时得多跳一层，日志要到脚本的输出里找。

剩下三条线咱们不逐段过，各交代一句。MSVC 线与 MinGW 线跑在 Windows 上，各自带编译缓存，MSVC 用 sccache，MinGW 用 ccache，两条线的 env 里都有 CPM_SOURCE_CACHE，把依赖库的源码缓存住。它们的注释里记着历史数字：MSVC 线原本没有缓存，每个 PR 全量重编 147 个工程，补上缓存才把重复劳动压下去。STM32 线的 Checkout 带着 submodules: recursive，paths 里的 third_party/libestdx 就是给它备的，两边正好对上。编译器本身的细节归卷首的构建与环境几篇，《编译器选项》《交叉编译与 CMake》都在那一组。第 1 章讲的是构建与 CMake 本身，站点目录里叫 CMake 基础。示例工程的安排归各示例目录，本篇只看 CI 怎么铺线。

落点收在这里：一个 workflow 管一类任务的多环境验证。示例代码动了，四条线一起开跑，Linux、两条 Windows、STM32 交叉各验各的，哪一条挂了，PR 那一路就被拦在合并前，直接推 main 的提交也会标成失败。MinGW 线注释里写的动机是链接层的分歧：Linux 上默认能链的库，Windows 的 MinGW 要显式链接才行，所以要提前在 CI 暴露。paths 过滤把重活圈在该跑的改动上，四个 job 把四类环境各配一台机器，咱们把两头合起来看，才是省资源的完整设计。

## deploy.yml：发布线的形状

build-examples.yml 是验证类的重头，deploy.yml 是发布类的样本，82 行，管把构建好的站点发到 GitHub Pages。咱们摘出原文件第 1 到 19 行，触发、权限、排队控制都在里面：

```yaml
name: Deploy VitePress

# 推到 main 即自动构建,产物作为一次性 artifact 部署到 GitHub Pages(不提交进任何分支)。
# 首次使用前:仓库 Settings → Pages → Source 必须选「GitHub Actions」(非 Deploy from a branch)。
on:
  push:
    branches:
      - main
  workflow_dispatch:

permissions:
  contents: read
  pages: write
  id-token: write   # deploy-pages 经 OIDC 验证部署来源,必需

# 同一时间只跑一个部署,排队中的不取消,保证最新一次一定部署成功
concurrency:
  group: pages
  cancel-in-progress: false
```

on 里只有两类事件：push 到 main，加 workflow_dispatch 手动，没有 pull_request。对照第 1 篇立过的分工就明白了：验证类挂 PR，代码没合进去就拦。发布类挂 push，代码进了主干才发。PR 阶段的站点验证不归它管，归 build-check.yml。deploy 的注释里写明两边的构建缓存使用相同规则，那篇贴过全文，咱们正好不用重贴。发布只认主干，是发布线的头一个形状约束。

permissions 段是第 1 篇没细讲的位子，咱们补上。它给整份 workflow 声明权限。contents: read 只给读仓库的权限。pages: write 与 id-token: write 这两项，是发布要用的授权。注释写明 id-token 的用途：deploy-pages 经 OIDC 验证部署来源，必需。OIDC（OpenID Connect，一套用短时凭据验证身份的协议）咱们不展开，指认位置就够：发布用的凭据是运行时按声明换来的短时凭据，配置里不存任何长令牌，整份 YAML 里找不到一处 secrets 引用。第 1 篇讲的原则在这里换了个形态：能公开的写 YAML，敏感的部分交给 GitHub 的机制，配置里只留声明。

concurrency 是另一张新面孔，咱们用白话讲就是排队：同一时间只让一个部署在跑，后来的排队等，排队中的不取消，注释里的理由是保证最新一次一定部署成功。没有这层的话，两次推送挨得近，两个部署同时动手，谁覆盖谁就看运气了。group: pages 是队列的名字，group 相同的运行排进同一条队。

jobs 下面两个 job，build 与 deploy。build 这个 job 咱们整段贴出，原文件第 21 到 71 行，跟 build-check.yml 的同款步骤可以对照着看：

```yaml
jobs:
  build:
    runs-on: ubuntu-latest
    steps:
      - name: Checkout
        uses: actions/checkout@v4
        with:
          fetch-depth: 0   # lastUpdated: true 需要完整 git 历史

      - name: Setup Python
        uses: actions/setup-python@v5
        with:
          python-version: '3.12'

      - name: Create Python virtual environment
        run: python -m venv .venv

      - name: Setup pnpm
        uses: pnpm/action-setup@v4

      - name: Setup Node.js
        uses: actions/setup-node@v4
        with:
          node-version: '22'
          cache: pnpm

      - name: Install dependencies
        run: pnpm install --frozen-lockfile

      - name: Restore build cache
        uses: actions/cache@v4
        with:
          path: site/.vitepress/.build-cache
          # 按提交归档,逐卷指纹决定复用;与 build-check.yml 使用相同规则。
          key: vitepress-build-v2-${{ runner.os }}-${{ github.sha }}
          restore-keys: |
            vitepress-build-v2-${{ runner.os }}-

      - name: Setup Pages
        uses: actions/configure-pages@v5

      - name: Build
        run: pnpm build
        env:
          NODE_OPTIONS: --max-old-space-size=6144   # 分卷并行构建仍需较大堆,防 OOM
          BUILD_CONCURRENCY: 8

      - name: Upload artifact
        uses: actions/upload-pages-artifact@v3
        with:
          path: site/.vitepress/dist
```

十个步骤咱们快步过：检出，装 Python，建 venv，装 pnpm，装 Node，装依赖，恢复构建缓存，配置 Pages，跑 pnpm build，上传产物。跟 build-check.yml 对照，装环境与构建缓存的规则两边一致，注释里写明使用相同规则。差别在恢复缓存之后，build-check 是构建完收工，deploy 是配置 Pages、构建、把 site/.vitepress/dist 打包上传，一路通向发布。deploy 这个 job 摘出原文件第 73 到 82 行：

```yaml
  deploy:
    needs: build
    runs-on: ubuntu-latest
    environment:
      name: github-pages
      url: ${{ steps.deployment.outputs.page_url }}
    steps:
      - name: Deploy to GitHub Pages
        id: deployment
        uses: actions/deploy-pages@v4
```

needs: build 是新的：它声明依赖，build 这个 job 跑成了，deploy 才开跑。build 挂了，deploy 直接跳过。第 1 篇说多 job 默认并行、互不等待，needs 就是把不等改成等它。environment 两行把部署环境和页面地址挂出来，url 引用的是部署步骤产出的地址（步骤带 id: deployment，deploy-pages 跑完把页面地址放在它的 outputs 里），咱们在 Actions 页签里能直接点进去看结果。

发布线的触发口收紧到主干，产物往仓库外送，注释原文说产物作为一次性 artifact 部署、不提交进任何分支，凭据从权限声明走。验证在 PR，发布在 push，两类 workflow 各守各的关口，咱们回头设计自己工程的发布线时，对照这个形状来摆就行。

## pdf.yml：plan、build、publish 三段链

700 行的 pdf.yml 压轴。它把各卷教程排版成 PDF，本篇不逐行讲，咱们按结构扫描的口径过骨架。三个 job，名字分别是 plan、build、publish，行号从原文件数出：

| job | 原文件行号 | 依赖 | 开跑条件 |
|---|---|---|---|
| plan | 42 | 无 | 手动触发，或 PR 打上 export-pdf 标签 |
| build | 137 | needs: plan | 无额外条件 |
| publish | 304 | needs: plan 与 build | 手动触发且勾选发布参数且书选 all |

触发的写法里有新东西，咱们摘出原文件第 3 到 26 行：

```yaml
on:
  pull_request:
    types: [labeled]
    branches: [main]
  workflow_dispatch:
    inputs:
      book:
        description: Book id from `pnpm pdf:list --json`, or `all`
        required: true
        default: all
        type: string
      language:
        description: Source language
        required: true
        default: zh
        type: choice
        options:
          - zh
          - en
      publish:
        description: Update the rolling pdf-latest Release (requires book=all)
        required: true
        default: false
        type: boolean
```

pull_request 多了个 types: [labeled]：不是 PR 的所有动作都触发，只有被打标签这个动作触发。配合后面 plan 里的 if，标签名还得是 export-pdf 才真正动起来。700 行的重活，普通 PR 连一个标签都不用打，它就不跑。workflow_dispatch 带了 inputs（输入参数），book、language、publish 三项，类型、默认值、可选项都写清楚。第 1 篇说过按钮之外还有参数，参数就声明在这里，咱们手动触发时页面上会看到表单，照着填就行。

plan 这个 job 的声明段，咱们摘出原文件第 42 到 55 行：

```yaml
  plan:
    name: Plan books
    if: >-
      ${{
        github.event_name == 'workflow_dispatch'
        || (github.event_name == 'pull_request'
          && github.event.action == 'labeled'
          && github.event.label.name == 'export-pdf')
      }}
    runs-on: ubuntu-latest
    outputs:
      matrix: ${{ steps.plan.outputs.matrix }}
      expected_books: ${{ steps.plan.outputs.expected_books }}
      expected_count: ${{ steps.plan.outputs.expected_count }}
```

它做的事不复杂：算出这次要构建哪些书。手动触发时按 inputs.book 选，PR 触发时按标签条件走。计算在名为 Validate selection and create matrix 的步骤里完成，脚本内容咱们不深讲，机制就一句：结果写进 job 自己的 outputs。outputs（产出位）是 job 留给下游的交接处，声明里列了 matrix、expected_books、expected_count 三个名字，下游挂上 needs 之后按名字取值。job 上的 if 决定它开不开工，条件的读法跟第 1 篇的表达式一样：手动触发，或者事件是打标签且标签名叫 export-pdf。两个入口对不上，plan 就不跑，后面整条链也跟着不动。

build 的声明只有四行，咱们摘出原文件第 137 到 140 行：

```yaml
  build:
    name: ${{ matrix.book }} (${{ matrix.language }})
    needs: plan
    runs-on: ubuntu-latest
```

分量全在 name 那一行。<span v-pre>&#36;{{ matrix.book }}</span> 与 <span v-pre>&#36;{{ matrix.language }}</span> 是表达式，每个构建 job 拿自己那一行的值当名字。矩阵（matrix）第 1 篇只报过名字，咱们在这里正式见面：静态矩阵是配置里写死一组组合，比如两本书两种语言排成四行。动态矩阵是运行时才算出来的，plan 算出这次选了几本书，矩阵就有几行，build 按行开工，一本书一个 job。哪本书挂了，页签里看名字就知道是哪本，名字里书名和语言都在。

失败时的现场保留也做了，咱们摘出原文件第 218 到 229 行：

```yaml
      - name: Upload failure diagnostics
        if: failure()
        uses: actions/upload-artifact@v7
        with:
          name: pdf-failure-${{ matrix.book }}-${{ matrix.language }}
          path: |
            .pdf-build/**/failure-diagnostics.json
            .pdf-build/**/index.html
            .pdf-build/**/*.css
          include-hidden-files: true
          if-no-files-found: ignore
          retention-days: 7
```

步骤带 if: failure()，白话读法是：走到这里时已经有失败发生，才执行这个步骤。它把失败那本书的构建现场打包上传，name 里带着 matrix.book 与 matrix.language，现场记在书名下，不跟别的书混。步骤上方的注释讲了为什么要传现场：分页失败在 runner 上没法本地复现，字体度量决定分页的位置，把 runner 自己的中间产物传上来，咱们才能拿它跟本地跑的结果做对照。注释是写给维护者的运维笔记，咱们读 workflow 时别跳过它们，这类笔记里常常藏着真问题。

publish 的声明段，咱们摘出原文件第 304 到 313 行：

```yaml
  publish:
    name: Publish pdf-latest
    needs:
      - plan
      - build
    if: ${{ github.event_name == 'workflow_dispatch' && inputs.publish && inputs.book == 'all' }}
    runs-on: ubuntu-latest
    timeout-minutes: 30
    permissions:
      contents: write
```

needs 写成列表，plan 与 build 两个上游都跑成了才轮到它。if 的三个条件合起来读：事件是手动触发、inputs.publish 勾了真、inputs.book 选了 all。平时 PR 导出的 PDF 只挂成 artifact，谁要谁下载。要把最新的全套发成持续更新的 Release，得手动触发、勾发布、选全部。三个条件卡住的是同一件事：别把半套的、来源对不上的构建发出去。plan 里对发布参数还做过一次预检，勾了发布的话，书必须选 all、语言必须是中文、触发必须在默认分支上，不满足就直接报错停下，后面整条链都不开工。publish 内部还有一道自查，步骤名叫 Refuse a stale default-branch build，发布前核对源头提交是不是默认分支的当前头，对不上就不发。上游条件加源头自查，咱们数下来，发布这个动作前后被围了好几层。

concurrency 在 pdf.yml 里也有一份，写法比 deploy.yml 的复杂，咱们摘出原文件第 34 到 39 行：

```yaml
# Publishing runs share one queue from the beginning, so an older, slower run
# can never move the rolling tag backwards after a newer run. Labeled PR
# previews use one replaceable run per PR; manual previews remain independent.
concurrency:
  group: pdf-books-${{ github.repository }}-${{ github.event_name == 'pull_request' && github.event.label.name == 'export-pdf' && format('pr-{0}', github.event.pull_request.number) || github.event_name == 'workflow_dispatch' && inputs.publish && 'publish' || format('run-{0}', github.run_id) }}
  cancel-in-progress: ${{ github.event_name == 'pull_request' }}
```

deploy 的队列是一条简单的 group: pages，pdf.yml 的队列名是运行时拼出来的表达式，咱们把它读成三种情况。发布运行都归到 publish 名下，共用一条队，注释里写了这么排的理由。旧的慢的运行不会把滚动 Release 往回挪，靠的就是它们排在同一条队里，按到来的顺序一个个执行，谁也不能插队把新发布顶掉。PR 导出的预览按 PR 号各排各的队，互不干扰。手动预览不带发布参数，每次运行落到独立的 run-{run_id} 队名上，互不相干。cancel-in-progress 按事件取值，PR 导出允许被新的运行顶掉，发布运行不取消。跟 deploy 的队列对照着看，同一个字段，约束的松紧跟着动作的风险走：预览被顶掉无所谓，发布被顶掉就出事。

骨架您闭着眼都能认出来，name、on、jobs 三段一样不缺，跟 hello.yml 是同一个三段式。复杂 workflow 多出来的是几样可调的配置：条件交给 if，顺序交给 needs，铺开交给 matrix，上游把结果交给下游用 outputs。配置再多，读法不变：读的时候顺缩进认从属，照 needs 排顺序，哪个 job 在什么条件下才跑，if 里写着。

## 六份文件合起来看

三份精读完，六份就在咱们眼前凑齐了。职责与触发的对应关系收成一张表，行数从原文件数出：

| 文件 | 行数 | 触发 | 干的活 |
|---|---|---|---|
| lint.yml | 46 | PR 指向 main | markdownlint 加 frontmatter 校验 |
| content-quality.yml | 33 | PR 带 paths 过滤 | 文档质量检查 |
| build-check.yml | 54 | PR 指向 main | 站点构建验证 |
| build-examples.yml | 246 | 手动加 PR 与 push，都带 paths | C++ 示例四线编译 |
| deploy.yml | 82 | push 到 main 加手动 | 站点发布到 GitHub Pages |
| pdf.yml | 700 | PR 打 export-pdf 标签加手动带参数 | 教程排版成 PDF |

表里有一条规律可看：一份文件挂什么触发，看它干的活有多重。lint、content-quality、build-check 三样轻验证全挂 PR，改动还没合进去就检查，检查不过 PR 就挂着。build-examples 是重验证，挂 PR 但用 paths 收窄范围，重活只在该跑的改动上花机器时间。deploy 挂 push 到 main，发布动作只认主干。pdf 最重，普通 PR 连它都惊动不了，要打上 export-pdf 标签或者手动带参数才动。六份互不干扰，各按各的 on 触发，您开一个 PR 时挂上来的检查，是触发条件对得上的那几份。

您给自己的工程配 CI 时可以直接借用这套分工：轻检查随手挂 PR，重构建按 paths 过滤，发布收紧到主干，最重的活挂手动加参数。文件多了不用怕，评审时改哪类任务就看哪份文件，diff 干净。

## 本章剩下的路

第 6 章四篇，咱们读完了前两篇。咱们在 deploy.yml 与 publish 里见过的动作，到《版本管理与发布》那篇会有更完整的语境，它管提交怎么切版本、构建产物怎么发出去。《文档站点质量环》管文档站点自己的质量检查怎么转。《版本管理与发布》与《文档站点质量环》两篇已经写好，可以从[章首页][ch06-index]进入。

## 关于输出可复现

本篇的事实口径跟第 1 篇相同，交代清楚：贴进正文的 YAML 全部来自仓库 .github/workflows/ 原文件，逐字一致，整段摘出的都标了行号，您拿原文件对得上。运行层没有实测：咱们的写作环境连不上 GitHub 的 runner，四条构建线的真实编译、Pages 的部署动作、PDF 的发布流程都没跑过，正文不以运行结果为事实。147 个工程这类数字引自原文件注释，没有另测，行数以原文件为准。

## 配套示例

本篇的案例就是仓库自己的 .github/workflows/，六个文件正文都出现过：build-examples.yml 摘了触发段与 host 线整段，deploy.yml 摘了头段、build job 与 deploy job，pdf.yml 摘了触发段与三个 job 的声明段、失败诊断段、并发控制段，lint.yml、build-check.yml、content-quality.yml 第 1 篇贴过全文或触发段。您想照着设计自己工程的 CI，就把任务按职责分份，从最轻的一份写起，跑顺了再铺第二份。练手模板 hello.yml 住在 code/examples/vol7/ci/minimal/，第 1 篇用它起步，本篇用不上。

## 参考资料

- [GitHub Actions 官方文档][actions-docs]，permissions、concurrency、needs 这些字段的总入口。
- [Workflow 语法参考][actions-syntax]，jobs 的 if、needs、strategy.matrix、outputs 条目都在这一页。
- [触发事件列表][actions-events]，pull_request 的 types 过滤与 workflow_dispatch 的 inputs 写法。
- [在 Actions 中使用 secrets][actions-secrets]，凭据的存放与引用，本篇的 OIDC 声明是它的近亲。
- [在矩阵中运行不同版本的 job][matrix-docs]，静态矩阵与动态矩阵的官方条目。
- [依赖缓存][cache-docs]，actions/cache 的 key 与 restore-keys 的正式说明。

[basics]: 01-github-actions-basics.md
[ch06-index]: index.md
[actions-docs]: https://docs.github.com/en/actions
[actions-syntax]: https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-syntax
[actions-events]: https://docs.github.com/en/actions/reference/workflows-and-actions/events-that-trigger-workflows
[actions-secrets]: https://docs.github.com/en/actions/how-tos/write-workflows/choose-what-workflows-do/use-secrets
[matrix-docs]: https://docs.github.com/en/actions/how-tos/write-workflows/choose-what-workflows-do/run-job-variations
[cache-docs]: https://docs.github.com/en/actions/reference/workflows-and-actions/dependency-caching
