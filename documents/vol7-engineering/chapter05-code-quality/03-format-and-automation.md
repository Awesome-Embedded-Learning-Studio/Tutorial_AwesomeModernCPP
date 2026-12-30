---
title: "格式化与自动化：排版交给 clang-format，检查交给退出码"
description: "缩进凭手感、空格看心情，diff 里一半的行跟逻辑无关：仓库的 .clang-format 把 messy.cpp 一次排齐、连跑两次输出一致，--dry-run --Werror 把没格式化变成退出码 1，.clang-tidy 把检查集固定进工程，pre-commit hook 在提交前自动把关，命令与输出全部来自实测"
chapter: 7
order: 3
tags:
  - host
  - cpp-modern
  - advanced
  - 实战
difficulty: advanced
platform: host
cpp_standard: [20]
reading_time_minutes: 22
prerequisites:
  - "vol7 ch05 02: Sanitizer"
  - "vol7 ch05 01: 静态分析"
  - "vol7 ch00 05: Modern CMake 项目结构：目录怎么摆，CMakeLists 怎么分"
related:
  - "Sanitizer"
  - "静态分析"
  - "Modern CMake 项目结构：目录怎么摆，CMakeLists 怎么分"
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 格式化与自动化：排版交给 clang-format，检查交给退出码

上一篇[《Sanitizer》][prev]里咱们把第 5 章的分工排过一遍：静态分析查写法层的毛病，Sanitizer 查运行时才现形的内存错误和未定义行为。两篇管的都是代码对不对，还有一层更基础的事两篇都没碰：代码长什么样。两个人写同一段逻辑，缩进一个两格一个四格，逗号后面一个带空格一个不带，diff 里一半的行跟逻辑没有关系，全是排版差异。

排版这一层咱们不想再交给手感和心情。示例在 `code/examples/vol7/format/` 下，`messy.cpp` 是一段没排版的代码，排版配置在 `code/.clang-format`。工具按配置把排版排齐，把“没格式化”变成一个非零退出码，再让 git 在提交前自动把关，这一篇走的就是这样一条链。

读完这一篇，您能拿仓库的 `.clang-format` 把代码排齐，能用 `--dry-run --Werror` 把检查跑起来，也能给自己配一个提交前自动把关的本地 hook，`.clang-tidy` 那一环让检查集跟着仓库走。CI 归第 6 章，还没讲到，本地这一套眼下就能落地。

正文贴的片段跟示例逐字一致，命令和输出咱们照录，会变的路径和条数收在文末交代。四样东西按链路的顺序登场：格式化工具、退出码、`.clang-tidy` 配置、git hook，每一环都实测过，没跑过的咱们不贴。

示例咱们都不配构建系统，单文件手动跑就够，工程化的接法跟第 1 篇对 clang-tidy 说的一样，配置落在仓库，工具跟着仓库走。

## 排版差异是 diff 里的噪声

前两篇的工具都在查“对不对”。clang-tidy 不运行程序就报悬空、漏 `override`、白花的拷贝，Sanitizer 跑起来抓越界和溢出，两路报告咱们都读过了。咱们把镜头挪一下，看另一类麻烦：代码是对的，长得乱。

“齐不齐”是另一层检查，它管的东西翻来覆去就几样：缩进的格数，行尾的花括号贴不贴，逗号和运算符旁边的空格，include 的排列顺序，长行折在哪个位置。这些差异单看哪一样都无关对错，凑在 diff 里就是一层接一层的红绿，您评审的时候得自己把它们滤掉。

滤掉是有代价的。咱们读 diff 的节奏是逐行扫，噪声行多一行就多花一口气，真正的逻辑行挤在里头，扫疲了容易放过。git 的按行对比遇上整段重排还会对不上行，两边的内容接不到一起，看得人更晕。

写成文档的排版标准咱们在不少工程里都见过，多数工程的结果是文档躺在角落没人翻，新代码照旧各写各的。标准要长在工具读的文件里才有约束力，人只跟工具打交道，不跟标准条文打交道。

差异从哪来？咱们数得出来的来路就有好几条：每个人的手感不同，编辑器的默认格式不同，从别的工程拷来的代码还带着别处的风格。靠人记约定来统一，记性会漂，靠评审时口头提醒，提醒会漏，工程一大，手工逐个文件排版也排不动。

噪声的代价还有一层在历史里。git 按行记每个改动的归属，一次纯排版的提交会把每一行的 blame 都改写，过几个月您回头查“这一行是谁改的”，查到的是那次排版，不是写逻辑的人。

所以这件事咱们从头就不想让人管：排版交给工具，diff 里剩下的才是人要审的逻辑。仓库自己就带着现成的例子，示例目录 `code/examples/vol7/format/` 里躺着 `messy.cpp`，咱们把它整份贴出来，跟示例逐字一致：

```cpp
// 一段没排版的代码：缩进乱、空格随意、一行塞太多
#include <cstdio>
#include <vector>
#include <string>
class Inventory{
public:
void add(const std::string& name,int count){items.push_back({name,count});total+=count;}
int total()const{return total;}
private:
std::vector<std::pair<std::string,int>> items;
int total=0;
};
int main(){
Inventory inv;
inv.add(std::string("apple"),3);
inv.add(std::string("banana"),7);
std::printf("total %d\n",inv.total());
return 0;
}
```

咱们逐句读下来，逻辑看得懂：一个 `Inventory` 类管进货和总数，`main` 里进两样货、打出总数。毛病全在排版上：`class Inventory{` 的花括号贴着类名，`add` 的函数体整个挤在一行，`public:` 顶着行首没有缩进，include 的顺序看着随心。首行的注释把文件的性质说明了，它自己倒是排得好好的。

同一目录里还有 `messy.formatted.cpp`，是同一份代码过完格式化之后的样子。两份文件的差异，就是格式化工具干的全部活。`code/.clang-format` 也不是摆设，本教程示例仓库自己的 C++ 代码就照它排，后面咱们拿它当样本读。

## clang-format：配置进，排版出

干活的工具叫 clang-format，跟 clang-tidy 同出 LLVM 一家，一个动排版，一个查语义，分工正好错开。它干的活一句话说得完：读入代码，按配置把排版结果交出来。装 LLVM 工具链的时候一般就带上了它，咱们本机的版本是 23.1.3 (LLVM)，出处统一记在文末的可复现一节。

示例的 README 里记着三条跑法：直接输出到标准输出，加 `-i` 就地写回，加 `--dry-run --Werror` 只检查不改。咱们在这一段走头一条，就地写回的 `-i` 记在 README 里，只检查不改的跑法留给下一段展开。

咱们把 `messy.cpp` 原样喂给工具，`--style=file` 让它从源码目录向上查找 `.clang-format`：

```terminal
$ clang-format --style=file messy.cpp
// 一段没排版的代码：缩进乱、空格随意、一行塞太多
#include <cstdio>
#include <string>
#include <vector>
class Inventory {
  public:
    void add(const std::string& name, int count) {
        items.push_back({name, count});
        total += count;
    }
    int total() const { return total; }

  private:
    std::vector<std::pair<std::string, int>> items;
    int total = 0;
};
int main() {
    Inventory inv;
    inv.add(std::string("apple"), 3);
    inv.add(std::string("banana"), 7);
    std::printf("total %d\n", inv.total());
    return 0;
}
```

咱们拿输出跟原文件对读。include 重排成了 `cstdio`、`string`、`vector` 的字母序。`class Inventory{` 变成 `class Inventory {`，花括号跟类名之间空出一格，类体换行缩进。`add` 的函数体从挤在一行摊成四行，一行一句。`public:` 和 `private:` 退到两格缩进，类的成员缩四格。`const std::string& name` 的 `&` 贴着类型。

`private:` 前面还空出了一行，咱们把它也记下。逻辑一个字没动，动的全是排版。

咱们从这次输出看，工具动的是空格、换行和行的顺序，没碰任何标识符、字面量和注释里的字。它的地盘就是排版，语义的事归 clang-tidy，两个工具分工清楚。

这些变化不是工具随手定的，每一项都能在配置里找到出处。`code/.clang-format` 咱们把头部摘出来：

```yaml
---
# .clang-format 配置文件
# 用于 clangd 格式化和代码检查
# 生成日期: 2026-02-15

# 基础风格: LLVM (简洁现代)
BasedOnStyle: LLVM

# 缩进设置
IndentWidth: 4
UseTab: Never
ColumnLimit: 100

# 大括号风格: 附加式 { 在语句末尾
BreakBeforeBraces: Attach

# 指针/引用星号位置: 左侧 (int* a)
PointerAlignment: Left
DerivePointerAlignment: false
```

头一行 `BasedOnStyle: LLVM` 是整个配置的底子：拿 LLVM 项目自己的风格打底，配置里没写的项全部跟着 LLVM 的默认值走。往下几项是工程自己的选择，咱们挨个念。`IndentWidth: 4` 把缩进定为四格，`UseTab: Never` 禁掉制表符，`ColumnLimit: 100` 给单行宽度划上限。`BreakBeforeBraces: Attach` 定花括号的位置，附加式，`{` 留在语句那一行的末尾。`PointerAlignment: Left` 定 `*` 和 `&` 贴哪边，贴类型那边，`DerivePointerAlignment: false` 关掉按文件现状猜对齐的脾气。

输出里的几处变化跟这几项一一对得上。成员缩四格来自 `IndentWidth: 4`，`class Inventory {` 和 `int main() {` 的花括号留在行尾来自 `BreakBeforeBraces: Attach`，`std::string& name` 的 `&` 贴着 `std::string` 来自 `PointerAlignment: Left`。您拿输出当配置的测验题，一处一处找出处，都找得到。

`ColumnLimit: 100` 在眼下的样本里看不出来：排完之后没有一行顶到上限，长行折行的样子它没演示。上限管的是大文件里的大行，一行代码超过 100 列，工具会替您折，折的位置也按配置来。

include 的重排在配置靠后的位置有出处，咱们把那几行也从仓库文件里摘出来：

```yaml
# 包含块排序
SortIncludes: true
IncludeBlocks: Preserve
```

摘录里那两行咱们补一句白话：`SortIncludes` 管的是 include 会不会重排，`IncludeBlocks: Preserve` 说的是按空行分好的块原样保留，块序不动，只在块内排。

短函数的处理咱们也能对上。`int total() const { return total; }` 整个留在一行，对应配置里的 `AllowShortFunctionsOnASingleLine: Inline`，类内定义的短函数允许单行。`private:` 前面空出来的那一行，配置里没有单独写项，它来自 LLVM 底子的默认安排。配置只写差异、底子管其余，是这类文件常见的写法，仓库根的配置写得更全，但思路是一致的。

没写的项去哪查，也有去处。文末参考资料里的 ClangFormatStyleOptions 一页列全了所有配置项和各风格的默认值，您想核对底子带来的行为，拿配置里写明的项当锚，其余的到那一页对。

配置头部注释里写着生成日期 2026-02-15，也写着它的用途：给 clangd 的格式化和代码检查用。您在编辑器里按快捷键格式化，clangd 读的就是这一套配置，跟命令行上的 clang-format 拉的是同一个文件，两边排出来的结果才不会打架。

配置文件跟着仓库进版本库，改它跟改代码走同一套评审。哪种缩进更好、花括号该不该换行，这类口味之争咱们不评，这一篇的立场只有一条：一个工程，一份配置，全工程的排版跟着它自动统一。

配置在咱们手里也是可以演进的。今天定四格缩进，哪天工程想改，改配置走一次评审，全工程拿 `-i` 重排一遍，一次性消化完，往后的 diff 回到干净的样子。改风格的事交给一次提交，不散在每天的代码里。

::: tip 改配置不会自动重排旧文件
您改配置文件，改的是往后的排版，已经躺在仓库里的文件不会自己变整齐。改完配置，拿 `clang-format -i` 把现有文件过一遍，让排版调整单独成一个提交，别跟逻辑改动混在一起，diff 才干净。
:::

还有一件事咱们专门验过：把同一份文件连排两次，两次输出一个字不差。格式化是收敛的，排过一遍的文件再过一遍，还是它自己。这一点听着理所当然，其实是格式化工具值不值得托付的底线，要是换个工具排完反而更歪，那它就不值得托付。您想亲自验，把输出存下来连跑两遍比一比就有数。

## dry-run：把“没格式化”变成退出码

排得齐只是半个故事，另一半是“怎么知道一个文件排没排齐”。咱们总不能靠眼睛逐行比对，几十个文件的工程更没法靠眼睛，得让工具给一个机器能读的答案。clang-format 的 `--dry-run` 干的就是这件事：不写文件，只检查，发现跟配置不符的地方照常报告。配上 `--Werror`，报告升级成错误，退出码跟着变成非零。

还是乱着的 `messy.cpp`，咱们跑一遍：

```terminal
$ clang-format --style=file messy.cpp --dry-run --Werror
messy.cpp:2:1: error: code should be clang-formatted [-Wclang-format-violations]
#include <cstdio>
^
messy.cpp:5:16: error: code should be clang-formatted [-Wclang-format-violations]
class Inventory{
               ^
messy.cpp:5:17: error: code should be clang-formatted [-Wclang-format-violations]
class Inventory{

[exit 1]
```

报告的格式跟 clang-tidy 的警告同款，文件、行、列加一句人话，咱们照着第 1 篇的路子读。检查名 `-Wclang-format-violations` 把性质写在名字里：clang-format 违规。行首的 `error:` 也认一下，第 1 篇说过 error 和 warning 的分量差别，error 拦构建，warning 只提醒。这里的 error 是 `--Werror` 把违规按错误对待的样子，拦下来的是这一次检查的退出码。

三处报告咱们挨个对回配置。第 2 行第 1 列指到头一个 include，对照格式化的输出，include 在这里被重排了，`vector` 原本排在 `string` 前面，`SortIncludes: true` 要求字母序，违规就落在这块的头上。

第 5 行的两条咱们也核一下，它们锚在 `class Inventory{` 上，列 16 正是花括号那一列：花括号贴着类名，配置要它空一格，类体挤在同一行，配置要它换行缩进。

咱们贴的是摘录，不是全量（全量有 32 处违规），贴出来的三处够把机制说清。`messy.cpp` 不动，您重跑的时候行号列号就不该变，这一点跟第 1 篇对悬空警告位置的道理一样，源码不动位置不动。

退出码咱们单独看一眼。它是单独取的，没有经过管道，1 是命令自己带回的。这个数就是给机器读的：脚本和流水线判断一步成没成，看的就是退出码。第 4 章跑 ctest，汇总行的 100% 或失败清单，让咱们一眼看到测试的走向，[《Sanitizer》][prev]那一篇里 ASan 把进程的退出结果改成 1，机器之间传话用的都是同一个数。

对照的那一半咱们也跑了。已格式化的文件过同一条命令，一行输出都没有，退出码 0。第 1 篇的 `dangle.cpp` 也过检，退出码 0，它写的时候就照仓库的格式来，四格缩进、花括号附加。工具不是见文件就报，写的时候守着配置写，过检是应该的。

咱们把同一个检查器的两副面孔摆在一起：乱文件交出违规清单加退出码 1，排过的文件零输出加退出码 0。“排没排齐”这个问题从此有了不用人看的答案。

过检不是挑出来的样子。工程里守着配置写的文件，跑出来的都该是零输出加退出码 0，报错才是例外，这样的预期您带进日常，检查器才有当门槛的资格。

`--dry-run` 不写文件这一点咱们单独说一句。检查和修改是两个动作，检查只回答“排没排齐”，改不改、什么时候改，决定权留在人手里。要就地写回，用的是 `-i`，README 里记着它，写回之后拿检查再过一遍，报告就该归零。这一篇的演示都走只查不改的路，排过的文件跟原件才好并排摆着。

两个开关各管一半，咱们分别看。`--dry-run` 管的是只查不改，`--Werror` 管的是把违规按错误对待，README 的原话是配了它有违规就报非零退出码。单独用 `--dry-run` 不带 `--Werror` 的样子咱们没有实测，就不贴了，两个一起用是能当检查器的形态。

您改起来也不难。报告只指位置，答案不在报告里，在工具手里：拿不带 dry-run 的命令把排版结果打到标准输出，对照着改，或者干脆 `-i` 写回。修排版是机械活，修悬空要人想，两码事。

工程里的文件不止一个，同一条命令逐个文件过就行。批量的循环咱们不在这一篇造，hook 那一段里 git 替咱们把文件清单列好了，到时候就能看到循环的样子。

退出码是机器能读的语言，这一环的落点咱们再念一遍：人读报告的文本，脚本读退出码，同一个检查，两种消费者各取所需。hook 能自动把关，靠的就是它。

## .clang-tidy：检查集固定进工程

clang-format 的配置在 `.clang-format` 里，clang-tidy 的检查集也有自己的配置文件：`.clang-tidy`。第 1 篇说过新版 clang-tidy 的脾气，不带 `--checks` 直接拒绝干活，报 `no checks enabled.`，所以那一篇的每条命令都挂着 `--checks` 明说开什么。`.clang-tidy` 改的就是这个局面，咱们把一份放进跑命令的目录，内容只有一行：

```text
Checks: '-*,bugprone-dangling-handle'
```

咱们再跑 clang-tidy，命令行上不带 `--checks`，跑的还是第 1 篇悬空的 `dangle.cpp`：

```terminal
$ clang-tidy dangle.cpp -- -std=c++20
/tmp/fmtdemo/dangle.cpp:10:29: warning: std::basic_string_view outlives its value [bugprone-dangling-handle]
```

悬空的警告原样报了出来，跟第 1 篇窄集跑的那一回是同一条，行、列、检查名一个字不差。检查集没有写在命令行上，它从目录里的 `.clang-tidy` 来。配置那串咱们也认一下：`-*` 关掉全部检查，再打开 `bugprone-dangling-handle` 一条，glob 的写法跟 `--checks` 后面的一模一样，逗号隔开、减号关闭、其余打开，第 1 篇拆过这套语法，这里原样沿用。

来源真的在配置文件里吗？咱们删掉它就验出来了。文件一删，同一条命令还原成第 1 篇的那个报错：

```text
Error: no checks enabled.
USAGE: clang-tidy [options] <source0> [... <sourceN>]
```

命令行参数和配置文件的分工，咱们摆清楚。`--checks` 答“这一次跑什么”，跟着手指走，敲什么是什么。`.clang-tidy` 答“这个工程永远跑什么”，跟着仓库走，clone 下来就在，谁跑都同一套。

还有个好处，咱们念一下：命令短了。第 1 篇里每条 clang-tidy 都拖着 `--checks` 的长串，现在命令行上只剩文件名，检查集的细节收进了文件，敲命令的人也不用把 glob 语法在脑子里过一遍。

Checks 一项就够咱们演示，是因为挑检查集的原则第 1 篇讲过了：出身看前缀，比例看值得过目的程度，宁窄勿宽。这一篇不重挑，只管把挑好的结果搬进文件，搬进来之后它就成了工程的一部分，改动走评审。

第 1 篇讲检查集的那一段说过，选定的检查组合要固定进项目配置，别让它跟着人的记性漂。落地就在这里：咱们把演示用的窄集写进 `.clang-tidy`（只带 `bugprone-dangling-handle` 一条。第 1 篇固定的是 `bugprone-*` 加 `clang-analyzer-*` 的组合，工程里照那个配），随仓库进版本库。新同事 clone 下来，装好工具一跑，出来的就是工程定的那一套，不用找老成员问检查集是什么。范围之争在配置合入的那一次谈完，往后工具替全工程执行。

两份配置文件咱们并排看一眼。`.clang-format` 管排版，`.clang-tidy` 管检查集，都可以放在源码目录里，都进版本库，干的是同一类事：工具读文件，不问人。这一篇过后，格式化和静态分析的用法都不再依赖任何一个人的记性。

配置固化这件事咱们在卷七里见过不止一处。编译参数的固化有 compile_commands.json，第 1 篇刚用过，构建档位的固化有 [《CMakePresets.json》][presets]，工具自身行为的固化就是这一篇的两份配置文件。

边界交代一句：`.clang-tidy` 里能写的不止 Checks 这一项，工具怎么找到配置文件、多个目录怎么各配各的，本篇没有实测，咱们只在演示目录里验了它生效与失效两态，往深里配以官方文档为准。

## git hook：提交前自动把关

配置有了，检查器有了，还差最后一环：人得记得跑。您格式化忘了跑、dry-run 忘了过，乱文件照样能溜进提交。git 的 hook 补的就是“记得”这一段：`.git/hooks/` 下放一个名叫 `pre-commit` 的脚本，git 在每次提交落定之前执行它，脚本退出码非零，提交就地打回。

hook 咱们只在 commit 的时候遇上，add、diff、log 这些动作都不经过它，日常用起来感知不到，只有提交那一刻它站出来。

咱们在演示的小仓库里装了一个实测过的 `pre-commit`，脚本整份贴出来：

```sh
#!/bin/sh
# 提交前检查所有待提交的 .cpp 是否符合 clang-format
for file in $(git diff --cached --name-only --diff-filter=ACM | grep '\.cpp$'); do
    clang-format --style=file --dry-run -Werror "$file"
done
```

脚本咱们念一遍。`git diff --cached --name-only --diff-filter=ACM` 列出暂存区里新增、复制、修改的文件，管道接 `grep '\.cpp$'`，留下以 `.cpp` 结尾的。for 循环把每一个交给 `clang-format --style=file --dry-run -Werror`，用的还是 dry-run 那一段的检查器，连参数都一样。清单的次序是 git 按路径字母序排的，`dangle.cpp` 排在 `messy.cpp` 的前面，跟 git add 的操作顺序没有关系。

咱们看检查不过的情形，哪个文件报错，clang-format 的退出码就是 1，这个非零值能不能让提交失败，取决于排在最后的是哪个文件：本篇的演示里乱文件排在干净文件之后，脚本带着它收场，提交就被拒了。要是干净的文件排在最后，脚本收场时退出码是 0，违规的文件反而混过去了。要堵住这个口子，hook 脚本得显式记下失败再退出，写法上多一行，实测咱们做的是最简单的版本，这里的局限照实说。git 拿到非零退出码，提交打回。循环的脾气也值得看一眼：检查器报错不打断循环，几个文件一起提交，几个文件的报错都会打出来，一轮看完再一起修，git 那边只看脚本收场时的退出码。暂存区里没有 `.cpp` 的时候，循环一次都不进，脚本退出码 0，提交照常走，这个 hook 只管 `.cpp`。

hook 里的 `--style=file` 咱们也念一句：它跟前面各节用的是同一个开关，指到哪份配置就按哪份查，检查的口径不因为换了入口就变。

演示仓是 `/tmp` 里另起的小仓，`init` 过一次，里面放了两份文件：`messy.cpp` 是另放的一份乱文件，`dangle.cpp` 从第 1 篇的示例目录 `code/examples/vol7/tidy/` 取来。咱们把两份都加进暂存区，提交：

```terminal
$ git add messy.cpp dangle.cpp && git commit -m "add code"
[commit exit 1]
```

提交被拒了。hook 打出来的全是 clang-format 的报错，咱们摘一段：

```text
messy.cpp:1:16: error: code should be clang-formatted [-Wclang-format-violations]
messy.cpp:1:17: error: code should be clang-formatted [-Wclang-format-violations]
messy.cpp:2:8: error: code should be clang-formatted [-Wclang-format-violations]
messy.cpp:3:34: error: code should be clang-formatted [-Wclang-format-violations]
messy.cpp:3:44: error: code should be clang-formatted [-Wclang-format-violations]
```

五条报错咱们核过，全部来自 `messy.cpp`。行列号跟 dry-run 那一回对不上，不必奇怪，演示仓里的 `messy.cpp` 是另放的一份乱文件，不是示例目录里的 `messy.cpp`，文件不同，行号自然不同。hook 也没有另写提示语，检查器报什么，提交的人就看到什么。历史里看一眼，提交没有进来：

```text
1947daf init
```

咱们把乱文件排齐之后再提交，这回放行了：

```text
[commit exit 0]
 2 files changed, 17 insertions(+)
 create mode 100644 dangle.cpp
 create mode 100644 messy.cpp
```

咱们再看历史，两个文件一起进了：

```text
25d732a add code: formatted
1947daf init
```

拒和放之间差的是什么？咱们把两回提交摆在一起看：代码的逻辑一个字没动，动的只有排版。检查器认的就是排版这一层，逻辑对不对它不管，那是前两篇工具的事。

链路到这里走完一圈，咱们串起来念：配置定排版，dry-run 出退出码，hook 拿退出码拦提交。乱文件在作者自己的机器上进不了历史，等不到评审的人来皱眉头。

hook 的局限咱们摆在明处。`.git/hooks/` 在 `.git` 目录里，`.git` 不进版本库，clone 不会把 hook 带过来，每位同事都得自己装一遍，有人不装，这一层的把关对他就形同虚设。本地 hook 是自己给自己的保险，管得了自己，管不了别人。

全员都要过的是 CI 那一层，提交进了远端统一检查，谁也绕不开。CI 的做法归第 6 章，按规划更新，咱们记着这个方向就行。脚本本身的安装步骤 (放哪、给执行权限) git 自己的文档写得更全，本篇只演示它跑起来的样子。

::: warning hook 只查 .cpp
您往暂存区里放的是头文件或者 CMake 文件，这个 hook 一个字都不查，直接放行。要覆盖别的文件类型，把脚本里 grep 的模式改宽，改完拿一个乱文件试一把，看提交会不会被拒，确认拦得住再交给日常用。
:::

## 三篇合起来看

第 5 章的三篇到这里都到位了，咱们把分工收拢一遍。[《静态分析》][analysis]管写法层的毛病，悬空、漏 `override`、白花的拷贝，不运行就报。《Sanitizer》管运行时，内存越界、有符号溢出，真跑起来才现形。这一篇管的是把风格统一和检查动作交给机器，排版不再凭手感，检查不再靠记性。

咱们把三篇合到同一层看，它们干的是同一类活：把机械的判断从人手里接过去。悬空不悬空、越界没越界、排没排齐，判定标准写得清楚，写得清楚的判定就交给工具。要人判断的部分还留在人手里，警告裁不裁是第 1 篇讲过的裁决办法，风格选哪种是配置合入时的一次性决定。

加上第 4 章的测试，咱们把工程里该机器管的事配齐了一圈：行为对不对归测试，写法有没有毛病归静态分析，运行时出不出事归 Sanitizer，排版齐不齐归这一篇。四条线各查各的，合起来替人守着代码。

第 6 章按规划把这套检查搬进流水线，本地 hook 是自愿的保险，CI 是全员共同的关卡，到那一篇再展开。咱们日常的节奏可以照这么摆：写完一个文件过一遍格式化，提交让 hook 把关，检查集跟着 `.clang-tidy` 走，三样都不占记性，习惯成了自然，排版差异从 diff 里消失就成了工程的默认状态。

您想动手，路子也平实：把示例目录的两份文件对着看一遍，拿仓库配置跑一遍格式化和 dry-run，体会配置和退出码之间的对应。然后在自己的工程根放一份 `.clang-format`，让命令行和编辑器读同一套配置。有 git 仓库的，照 hook 那一段的样子装一个最小的 `pre-commit`，装法照 git 自己的文档办，装好之后怎么验，正文走过一遍。

这三样配齐之后，新进的文件从写下来的那一刻就在同一个排版里，咱们要审的 diff 从此只剩逻辑，把守的事交给配置和退出码。

## 关于输出可复现

贴过的命令和输出来自一次实测：WSL2，clang-format 23.1.3 (LLVM)，配置用`code/.clang-format`，2026-11-30。hook 那一段用的是本机的 git，tidy 那一段的演示目录是 `/tmp/fmtdemo`，hook 的演示仓也在 `/tmp` 里另起，都不是示例目录。咱们把当时的环境交代在这里，您跑起来是您自己的路径。

格式化的输出跟着两样东西走：工具版本和配置文件。工具升级、配置改项，输出就可能挪动，您那边跑出来跟正文有个别出入，不算跑错。对法跟前两篇一样，对结构：include 排成字母序，类体换行缩进，花括号附加在行尾，这些是配置写明的，版本不动它们就不动。

示例里 `messy.formatted.cpp` 就是那次格式化输出的存档，您拿它跟正文对读，应该逐字对得上，对不上就查版本和配置两样。

退出码只有 0 和 1 两个值，跟着文件排没排齐走。版本影响的是报错文本和行列号，不是退出码本身。`messy.cpp` 和 `messy.formatted.cpp` 这对文件您拿去重跑，报告的位置应该能对上，对不上的时候，看看本机的配置跟仓库根的是不是同一个文件。

hook 那两屏输出咱们交代一下口径。报错那五行是 git commit 输出的摘录，不是全量，摘的是 messy.cpp 的报错行。提交被拒的时候，git 会把 hook 的输出原样交回给提交的人，看到多长跟违规多少走。

配置文件怎么被工具找到、子目录要不要另放一份，咱们本篇没有实测，展开以官方文档为准。hook 演示的输出摘自那次实测，git 的版本跟机器走，hook 的机制本身很稳。

## 配套示例

示例在 `code/examples/vol7/format/` 下，咱们把四份文件过一遍：

- `messy.cpp`：没排版的原件，正文贴过整份，dry-run 的报错摘录（正文贴了三条，全量不止）都从它身上来。
- `messy.formatted.cpp`：同一份代码过完格式化的存档，跟正文贴的输出逐字一致。
- `dot-clang-format.example`：`code/.clang-format` 的存档副本，点开头的文件名在网页上不显示，这里改名存放。
- `README.md`：格式化、就地写回、只检查三条跑法各一行，还交代了 `--style=file` 去哪找配置。

您想亲手走一遍，进示例目录照 README 的命令跑，输出跟 `messy.formatted.cpp` 对读。改小的去处也留了一个：把 `.clang-format` 里的 `IndentWidth` 改成 2 重跑一遍，缩进跟着变，配置项和输出之间的对应看得更真切。

## 参考资料

- [clang-format 官方文档][clang-format-docs]，`--style=file`、`--dry-run`、`-Werror`、`-i` 这些命令行参数的说明出自这里。
- [ClangFormatStyleOptions][clang-format-style-options]，`.clang-format` 的完整选项表，`BasedOnStyle` 的打底机制和每一项的默认值都在这里，仓库配置没展开的项以这一页为准。

[prev]: 02-sanitizer.md
[analysis]: 01-static-analysis.md
[presets]: ../chapter01-cmake-fundamentals/04-cmake-presets.md
[clang-format-docs]: https://clang.llvm.org/docs/ClangFormat.html
[clang-format-style-options]: https://clang.llvm.org/docs/ClangFormatStyleOptions.html
