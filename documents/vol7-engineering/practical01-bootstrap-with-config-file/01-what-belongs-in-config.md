---
title: "配置文件管什么"
description: "实践话题开篇。从一个写死在源码里的问候语出发，讲配置文件为什么出现：改值不用重新编译，一份代码配多份配置，密钥不进仓库。再按格式认常见的配置文件，拿一份 greet.yaml 从顶层往下读，认得 YAML 的映射、序列、嵌套、标量与注释"
chapter: 7
order: 1
tags:
  - host
  - cpp-modern
  - beginner
  - 入门
difficulty: beginner
platform: host
reading_time_minutes: 15
prerequisites:
  - "vol7 ch00 01: 从一个文件到用上一个库"
  - "vol7 ch00 03: 一个 C++ 项目从写完到交付"
  - "vol7 ch06 01: GitHub Actions 基础"
related:
  - "CMakePresets.json——从 cmake -D 老式到 --preset 可复现"
  - "依赖与 C++ 标准"
  - "读进来：用 yaml-cpp 读配置"
---

# 让我们从配置文件开始起飞

不错，所以现在我们从配置文件开始吧。笔者选择这个，是因为项目的可配置化，是解耦合项目Hard Encoding的一个重要的措施。

> Agent本质也是一个极端高效的代码编写工具，如果我们到处离散逻辑，Agent必然也会消耗大量的Token来检索和梳理逻辑，所以，代码编写的可以配置，符合工程直觉，是可以极大的加速问题排查和需求开发的。Be Tidy Man!

# 配置文件管什么

## 改一个值，就得重新编译

有一个问候程序，问候语“你好”写死在源码里，运行起来对谁都只说这一句。写死的意思是，值直接出现在源码语句里，想改只能改源码，书面上叫硬编码（Hard Encodings）。产品那边要把“你好”换成“早上好”，咱们跟着把改动走一遍：打开源码，找到写着问候语的位置，把三个字敲进去，保存，下班。

改动本身到这儿就做完了，用不了一分钟。后面的事跟问候语没有一点关系，由于代码上看起来您却一步都省不掉。重新构建，把源码再编译一遍，得到新的可执行文件。重新发布，把新的可执行文件送到用的人手里，让他们换掉旧的。

发布的代价随程序而异。桌面工具要让每个用的人重新下载、重新安装，服务器上的程序要运维重新部署。您写的程序用的人越多，这一步越费事。

躲不掉的原因在 C++ 的工作方式上。咱们改的是源码，程序跑的是编译出来的机器码，源码里的字换了，旧的可执行文件里还是旧的字。不重新编译，改动就到不了程序里。这跟工具链好不好用没有关系，编译型语言都是这么工作的。

这还只是一个人的小程序。真到了工程里，咱们往上再叠三层，每一层都是日常会发生的事。

第一关是真要换，大概率要求改的人是不会C++的。往往他们是运维、测试、产品。您让他们开编译器改源码，不合理。风控，权限就够你头疼的。而且还有可能乱改，出问题了追查也麻烦。

> 咱们替他们数一数，改三个字要会什么。装一套编译工具链，把仓库拉下来，在源码里找到该改的位置，改的时候不碰坏别的字符，最后跑构建。这些本事跟他们的本职工作没有关系。最后大概率到您这里就是：你们做的啥玩意，我改个东西还费劲。

改错的余地也大。改错一个引号，整个工程编不过，报错信息也不是写给非程序员看的，您让产品同事来干，他多半卡在这儿。

第二层说的是一份代码要跑在多处。同一个程序部署到十台机器，每台机器的地址、名字、开关各不相同。值写死在代码里，咱们就得编十个版本，或者改一次编一次。

咱们把场景换成开发里常见的样子。开发的时候连本机的数据库，上线连正式环境的数据库，程序是同一个，地址不一样。值写死在代码里，开发环境和正式环境就没法共用一个可执行文件。

两条路咱们都不想走。编十个版本，十个可执行文件几乎长得一样，哪个发给哪台机器全靠人记，发错了也看不出来。改一次编一次，每部署一台就走一趟完整流水线，头一层的麻烦原样再来一遍。

第三层是密钥进了代码。数据库密码写在源码里，源码进了仓库，仓库一公开，密码跟着公开。咱们把三步连起来看，没有哪一步是操作失误，每一步都是日常动作。

第三层有一句现成的检验，出自 12-factor 的 Config 一节<RefLink :id="1" preview="Adam Wiggins, The Twelve-Factor App, III. Config, 2017" />，咱们把原句请出来：

> A litmus test for whether an app has all config correctly factored out of the code is whether the codebase could be made open source at any moment, without compromising any credentials.

12-factor 直译是十二要素，它是给部署在服务器上的应用立的一份清单，这句话的检验对任何程序都成立。您可以拿它问自己：手上的代码能不能随时开源，而不泄露任何凭据。凭据是密码、密钥、令牌这类只该让程序自己知道的东西。答得上能，配置就已经全部从代码里搬出去了。

咱们把它用到开头那个程序上。问候语写死在源码里，开源了也不泄露什么，检验照样通过。可检验通过只说明它没泄露，不说明写死是对的。写死的值轻重不一样，问候语写死只是不方便，密码写死是事故，解法却是同一个。

三层叠完，咱们可以给配置文件下定义了。配置就是安排、设置，配置文件就是把程序该怎么设置写下来的文件。说得更准一点，程序里有一部分值会变，变的节奏和原因跟代码不一样。代码改一次要重编重测，值改一次只是换个字符串。

咱们把会变的值从代码里搬出来，放进一份单独的文件，**程序运行的时候才去读它。文件里的每一个值叫一个配置项**。

> 啊哈，看到了吧，我们穿起来了我们学到的知识：标准库的文件IO！

咱们把“程序运行的时候才去读”多看一眼。多数程序在启动时打开文件，把值读进内存，之后跟写在代码里的值一样用。文件改了，程序下次启动读到的就是新值，程序本身一个字节都没有变。

咱们回头看，开头三层各得了一个答复。改配置不用重新编译，运维和产品打开文件改字就行，编译器不用开。

一份代码配多份配置，十台机器共用同一个可执行文件，各读各的文件，咱们不用再记哪个文件该发给哪台机器。

密钥不进仓库。密码放进仓库外面的配置文件，由部署的人保管，您拿 12-factor 那句检验去问，答得上能。

仓库里就有一个现成的例子，让咱们看到改值不用重编是什么样子，它是站点工程自己的 `package.json`。这个文件跟 C++ 没有关系，是给包管理器 pnpm 读的。咱们看文件头 20 行，摘录：

> PS：这里的Json是截取的，有朋友问我说你这个Json没闭合，对，的确没有闭合，有左大括号，没有右边的，之后自己写的话注意一下，可以参考我们Github项目的package.json进行阅读。虽然没啥好读的，要懂了就跟我一起来做大前端（笑

```json
{
  "name": "tamcpp-exp-vitepress",
  "version": "0.10.0",
  "private": true,
  "type": "module",
  "packageManager": "pnpm@11.18.0",
  "scripts": {
    "dev": "pnpm build:theme && tsx scripts/build_asm_playground.ts && vitepress dev site",
    "check:links": "node scripts/run_python.mjs scripts/check_links.py",
    "build:theme": "tsx scripts/build_theme_tokens.ts",
    "build:asm": "tsx scripts/build_asm_playground.ts",
    "build": "pnpm check:links && pnpm build:theme && pnpm build:asm && tsx scripts/build.ts",
    "build:single": "pnpm check:links && pnpm build:theme && vitepress build site",
    "pdf": "tsx scripts/pdf/cli.ts",
    "pdf:list": "tsx scripts/pdf/cli.ts --list",
    "test:pdf": "tsx --test scripts/pdf/test/*.test.ts",
    "test:judge": "tsx --test site/.vitepress/theme/utils/judge.test.ts site/.vitepress/theme/utils/quiz-data.test.ts",
    "test:weekly": "tsx --test site/.vitepress/theme/utils/weekly.test.ts site/.vitepress/theme/utils/cpp-check.test.ts",
    "test:community": "node --import tsx --test site/.vitepress/config/article-contributors.test.ts site/.vitepress/config/community-manifest.test.ts",
    "test:theme": "node --import tsx --test site/.vitepress/theme/theme-runtime.test.ts",
```

`"private": true` 和 `"version": "0.10.0"` 是两个值。`scripts` 段里的命令，您一条一条看下去，没有一条提到它们。改 `version` 的数字，或者改 `private` 的取值，命令一个字不用动。

您可以翻一眼完整的文件核对。`version` 和 `private` 各出现一次，都在头 5 行，后面的依赖版本和脚本谁也不引用它们。

它装的是值，pnpm 每次运行都重新读它，所以它就是站点工程的一份配置。文件是 JSON 写的，跟 C++ 没有半点关系，咱们讲的道理却是同一条：值放在代码外面，改值就不用把程序重新产出一遍。

## 配置文件长什么样

配置文件长什么样，格式说了算，咱们待会儿按格式认。认之前有一条要拿在手里：配置文件装的是值。

步骤的顺序、分支的走向属于逻辑，哪怕写在 YAML 里也算代码。仓库的 workflow 就是如此，它是 GitHub Actions 的流水线定义文件，写的却是做什么、接着做什么，拉取代码，装 Python，跑检查，一步接一步。您把顺序调换，流水线的行为就变了，所以改 workflow 得按改代码来对待。

配置文件只回答“是什么值”，不回答“怎么做”。判据到此为止，咱们不把它展开成一套判别法。

格式有好几种，咱们按格式认常见的两种，每种贴一段仓库里真有的文件。

YAML 的例子，咱们取 `.github/.pre-commit-config.yaml` 的头 11 行，摘录：

```yaml
# Install with: pnpm hooks:install

repos:
  # Markdown linting
  - repo: https://github.com/igorshubovych/markdownlint-cli
    rev: v0.38.0
    hooks:
      - id: markdownlint
        args: ['--config', 'documents/.markdownlint.json']
        files: '^documents/.*\.md$'
        exclude: '^documents/.*\bindex\.md$'
```

层级靠缩进表示，缩进就是行首的空格。`repos` 是顶层的一个键，名下挂着一个列表，列表里您能看到一个条目，条目里有 `repo`、`rev`、`hooks` 三项。

您顺着空格数下去。条目比 `repos` 多缩进两格，`rev` 和 `hooks` 跟短横线后面的 `repo` 对齐，属于同一个条目。`hooks` 名下又是一个列表，列表的条目用短横线开头，短横线比 `hooks` 多缩进两格，`id`、`args`、`files`、`exclude` 跟在短横线后面。花括号和方括号一个都没有，层级全写在缩进里。

井号开头的是注释，从井号到行尾都算。第 1 行告诉维护的人怎么装钩子，第 4 行说明下面的条目是干什么的。咱们读文件的人靠这两句看懂意思，机器读的时候跳过它们。

JSON 的例子，咱们取 `documents/.markdownlint.json` 的头 8 行，摘录：

```json
{
  "default": true,
  "MD013": false,
  "MD024": {
    "siblings_only": true
  },
  "MD033": false,
  "MD041": false,
```

JSON 的层级不靠缩进，靠花括号和方括号。`MD024` 的值是一个花括号包起来的小对象，里面再放 `siblings_only`。行首那些空格是给人看的，您把它们全删掉，文件照样合法，层级一点不变。

它机器好读，可是写不了注释，JSON 规范没有注释这一说。咱们把 `documents/.markdownlint.json` 的 29 行从头翻到尾，一句注释都没有。每个规则编号管什么，文件里没处写，读的人只能另外去查 markdownlint 的规则说明。

咱们统一一下叫法。上面两段里，冒号左边的名字叫键，右边的叫值，YAML 和 JSON 都这么叫。所谓层级，就是一个键的值里再套着别的键和值。

环境变量和命令行参数也是配置的来路，本篇不展开。咱们把两种格式收成一张小表：

| 格式 | 靠什么表示层级 | 能不能写注释   | 仓库里的例子                         |
| ---- | -------------- | -------------- | ------------------------------------ |
| YAML | 缩进           | 能，井号到行尾 | `.github/.pre-commit-config.yaml`            |
| JSON | 花括号和方括号 | 不能           | `documents/.markdownlint.json`、`package.json` |

格式不止一种，选的时候看谁来改、谁来读。配置文件多半给人改，能写注释、不用记符号的 YAML 常被选中，咱们接下来读的就是它。

## 拿一份 greet.yaml 读到底

示例文件叫 `greet.yaml`，是给一个问候程序准备的配置，放在配套示例目录里，位置写在文末。咱们把它全文贴在下面，后面每个概念都指回它的某一行，不另起别的片段：

```yaml
# greet 的配置：问候语、重复次数、默认问候名单、输出开关
greeting: 你好
repeat: 2

default_recipients:
  - 小明
  - 小红
  - 小刚

output:
  color: true
```

整份文件读进来是一棵树。树里能有什么，YAML 规范第 1 章<RefLink :id="2" preview="YAML 1.2.2 规范, 第 1 章 Introduction to YAML" />给了三样基础件，咱们把原句请出来：

> There are many kinds of data structures, but they can all be adequately represented with three basic primitives: mappings (hashes/dictionaries), sequences (arrays/lists) and scalars (strings/numbers).

映射、序列、标量，一份 YAML 文件里只有这三样东西。咱们拿着 greet.yaml 从顶层往里走，一个一个认。

咱们把树说得具体一点。树根是整份文件，从树根分出四个枝，就是四个键。`greeting` 和 `repeat` 的枝上各挂着一个值，`default_recipients` 的枝上挂着三个名字，`output` 的枝上再分出一小枝，挂着 `color`。

您看头一行的注释，它把四个键管什么列了出来，问候语、重复次数、默认问候名单、输出开关。键名是写程序的人起的，程序需要哪几个值，文件里就有哪几个键。

第 4 行和第 9 行是空行，只是把三组配置隔开，不算键。咱们数顶层的时候不数它们，解析结果里也看不出它们来。

咱们从映射认起，它是键值对，写法是冒号加一个空格。第 2 行 `greeting: 你好` 和第 3 行 `repeat: 2` 都是映射，冒号左边是键，右边是值。

咱们让 PyYAML (Python 的一个 YAML 解析库) 读第 2 行和第 3 行，得到 `{'greeting': '你好', 'repeat': 2}`。

::: warning 冒号后面要有一个空格
`greeting:你好` 不算键值对。PyYAML 把它读成一个字符串，键和值都没有了。咱们手写的时候，冒号、空格、值，三样都要有。
:::

咱们接着认序列，它是列表，每个条目用短横线加一个空格开头，一行一个。第 6 行到第 8 行的三个名字就是序列，PyYAML 读出来是 `{'default_recipients': ['小明', '小红', '小刚']}`，方括号括起来的是一个字符串列表。

您看第 5 行，冒号右边是空的，值不在同一行，在缩进一层的下面三行。三个名字都挂在 `default_recipients` 名下，靠的就是多缩进的两格。

缩进几格，YAML 没有硬性规定。greet.yaml 用的是两格，咱们试过把 `color` 那一行改成四格缩进，PyYAML 读出来的结果不变。

咱们接着看嵌套，缩进往里一层，就是下一级。`output` 的值本身又是一个映射，往里缩进两格，里面眼下只有 `color: true` 一项。

您顺着缩进认从属，`color` 属于 `output`，`output` 属于整份文件的顶层。所以第 11 行那个 `true` 管的是输出带不带颜色，正是头一行注释里说的输出开关。

咱们最后认标量，它是单个值。`你好`、`2`、`true` 都不加引号，解析器按写法认类型，写成数字的样子就是数字，写成 true 的样子就是布尔。

咱们让 PyYAML 把整份 greet.yaml 读一遍，结果是：

```text
{'greeting': '你好', 'repeat': 2, 'default_recipients': ['小明', '小红', '小刚'], 'output': {'color': True}}
```

您看 `你好`，它带着引号，是字符串。`2` 没有引号，是整数。`true` 成了 `True`，是 Python 里布尔值的写法。

您再看一眼结果里的键名。`greeting`、`repeat` 这些名字都带着引号，是字符串，键也是标量。

您再数一数，greet.yaml 里只出现了字符串、整数、布尔三种标量，别的一样没有。

::: tip 布尔只写 true 和 false
YAML 1.1 把 `yes`、`no`、`on`、`off` 也认成布尔，1.2 不认。同一个文件换一个解析器，值的类型就变了。咱们只写 `true` 和 `false`，两个版本解析一致。
:::

上面贴的解析结果全部来自 PyYAML 6.0.3，它实现的是 YAML 1.1。greet.yaml 只用了 1.1 与 1.2 解析一致的那部分写法，您拿实现 1.2 的解析器读同一份文件，结果应当相同。

注释从井号开始，到行尾为止。greet.yaml 的头一行就是注释，咱们靠它知道文件里管什么。解析结果里找不着它，它是写给读文件的人看的，自己写配置的时候也该这么写。

咱们把规范 3.2.3.3 讲注释用途的原句请出来<RefLink :id="2" preview="YAML 1.2.2 规范, 3.2.3.3 Comments" />，它举的典型例子正是配置文件：

> The usual purpose of a comment is to communicate between the human maintainers of a file. A typical example is comments in a configuration file.

咱们认过的映射、序列、注释都是块式写法，靠缩进和换行表示范围。规范第 2 章<RefLink :id="2" preview="YAML 1.2.2 规范, 第 2 章 Language Overview" />把它们总结成一段，原句是：

> YAML's block collections use indentation for scope and begin each entry on its own line. Block sequences indicate each entry with a dash and space ("- "). Mappings use a colon and space (": ") to mark each key/value pair. Comments begin with an octothorpe (also called a "hash", "sharp", "pound" or "number sign" - "#").

原句里的 octothorpe 就是井号，括号里列的 hash、sharp、pound 都是它在英文里的别名。咱们不用管这些别名，井号开头是注释，认得这个就够了。

## 文件有了，还没有程序读它

回到开头那个问候程序。它的问题本篇给了答复：会变的值搬到配置文件里，改值不用重新编译，一份代码配多份配置，密钥不进仓库。常见的格式咱们认了 YAML 和 JSON 两种，greet.yaml 也顺着缩进读到了底。

咱们把眼光放回产品那边。等程序学会读配置文件，要换成早上好，改的就是文件里的字，保存就完事，编译器不用开。眼下还不到那一步，greet.yaml 只是一份文件，配套示例里的程序不读它，问候语还写死在源码里。

按规划，下一篇《读进来：用 yaml-cpp 读配置》会带咱们把第一个第三方库引进工程，让程序把 greet.yaml 读进去。本篇到这儿。

## 配套示例

您打开 `code/examples/vol7/practice-config/01-config-channels/greet.yaml`，看到的就是上面贴的 11 行。同目录下还有 `CMakeLists.txt` 和 `main.cpp`，是配套的问候程序，本篇用不着它们，也没有程序要跑，不需要构建。

解析结果全部来自 PyYAML。您想自己看一遍，在仓库根目录跑下面一行命令，用的是仓库虚拟环境里装好的 PyYAML：

```console
$ .venv/bin/python -c "import yaml; print(yaml.safe_load(open('code/examples/vol7/practice-config/01-config-channels/greet.yaml', encoding='utf-8')))"
{'greeting': '你好', 'repeat': 2, 'default_recipients': ['小明', '小红', '小刚'], 'output': {'color': True}}
```

您跑出来的输出，跟正文贴的逐字一致。

## 参考资料

正文引到的两份外部文献，咱们列在卡里，编号与正文的引用标记对应。正文贴的三个仓库文件逐字取自工作区现状，摘录处标了行数。配套示例在 `code/examples/vol7/practice-config/01-config-channels/greet.yaml`，解析命令见上一节。

<ReferenceCard title="参考文献">
  <ReferenceItem
    :id="1"
    author="Adam Wiggins"
    title="The Twelve-Factor App — III. Config"
    publisher="12factor.net"
    :year="2017"
    chapter="Store config in the environment"
    url="https://12factor.net/config"
  />
  <ReferenceItem
    :id="2"
    author="YAML Language Development Team"
    title="YAML Ain't Markup Language (YAML™) Specification, Revision 1.2.2"
    publisher="yaml.org"
    :year="2021"
    url="https://yaml.org/spec/1.2.2/"
  />
</ReferenceCard>
