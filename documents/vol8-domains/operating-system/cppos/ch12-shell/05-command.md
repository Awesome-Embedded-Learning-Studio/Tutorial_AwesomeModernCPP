---
title: "敲 help 有回应，怎么在目录里找不到它？"
description: "让 shell 分出命令名和参数，亲手写两个内置命令，拿同名文件和无效程序试一试名字到底交给谁。"
chapter: 12
order: 5
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 敲 help 有回应，怎么在目录里找不到它？

咱们[上篇把字敲进去了](./04-prompt.md)，结果敲 `exit` 出来的是 `line: [exit]`，您还得再按一次回车才能走。笔者想把这件事倒过来。您在空行上按回车就接着等下一行，等您真敲了 `exit` 才退出。

您还记得咱们怎么写 `cat` 和 `write` 的吗？假如也照原来的办法在 `user/commands` 里添个 `exit.cpp`，让它的 `Main` 返回 0，等您敲了 `exit` 就调 `Spawn("exit")`，这个零到底是谁的退出码呢？

新建出来的孩子确实退出了，可原来等在 `Wait` 里的 `shell` 拿到零，转头又给您打出了一串 `"cppos> "`。咱们忙活了一趟，该退出的那个程序还在。笔者打算让 `shell` 自己认出 `exit`，直接结束它自己的命令循环。像这样由命令解释程序自己处理的命令，咱们把它叫作内置命令。您在 Bash 手册里也能看到 builtin 这个词。<RefLink :id="1" preview="Bash 的内置命令由 Shell 本身执行，exit 用来退出当前 Shell。" />

## 拿到一行字，咱们还得找出名字

请您回到 Ubuntu 终端。要是还在上回的 `"cppos> "` 后面，在空行上按一下回车就能退出来了。咱们在本篇改过代码以后，空行就不能再用来退出了。

```bash
cd ~/cppos-lab/mine
export PATH="/usr/lib/llvm-20/bin:$PATH"
export CPPOS_RV64_CXX_HEADERS="$HOME/cppos-lab/toolchain/usr/riscv64-elf/include/c++/16.2.0"
nano user/runtime/line.hpp
```

这次请您别去动刚写好的 `Line`。咱们往上找 `Command::parse`，第十一站 `write` 收到文件名和正文的时候就用过它。现在笔者想把整行都交给它，您看看会得到什么。

```text
  write  note a  b
```

请您拿手指从开头的两个空格往后挪。头一个 `while (*text == ' ')` 跳过了空格，指针就停在了 `w` 上。接下来咱们把 `w` 到 `e` 的五个字母写进 `name_`，再补上结尾的零。碰到 `write` 后面的空格，咱们又往后挪过两个位置，到了 `n`，这里才是 `args_` 指着的地方。

您还记得咱们上回为什么特地把两个字母中间的空格留下来吗？因为 `Command` 只分开最前面的一个名字和后面那一整段字。`args_` 指着的仍然是 `note a  b`，连中间的两个空格都在。等 `write` 跑起来了，它还要用自己的 `Command` 再分一次。这回咱们得到的名字才是 `note`，剩下的 `a  b` 就是正文。

您要是只敲了个 `hello`，后面没有跟着的参数，`args_` 就指着行末的零。那要是连 `hello` 都没敲呢？`parse` 照样能给咱们一个 `true`，只不过得到的名字是空的。可要是名字长过了 15 个字节，或者后面的参数超过 127 个字节，`parse` 交回来的就是 `false`。笔者想让空行安安静静地过去，名字或参数太长才提醒您。

## 把临时打印方括号的函数换掉

咱们这回只动 `user/system/shell.cpp`。请您在 `Shell` 里面找到原来的 `execute` 声明，下面加一个 `run_child` 的声明。改完类的定义长这样，前面的头文件和 `namespace {` 原样保留。

```cpp
class Shell {
public:
    int run();

private:
    [[nodiscard]] bool execute() const;
    static void        run_child(const Command& command);
    Line               line_;
};
```

请您把原来打印 `line: [` 的 `Shell::execute` 整个换成下面的函数。咱们把底下负责 `Read` 和回显的 `Shell::run()` 连同 `Main` 都原样留下。

```cpp
bool Shell::execute() const {
    Command command{};
    if (!command.parse(line_.text())) {
        Print("name or arguments too long\n");
    } else if (command.matches("exit")) {
        return false;
    } else if (command.matches("help")) {
        Print("help hello ps mem ls cat NAME write NAME TEXT test exit\n");
    } else if (!command.empty()) {
        run_child(command);
    }
    return true;
}
```

请您把手指按在最后的 `return true` 上面，顺着前面的条件挨个找找，哪一种情况走不到这里？只有名字正好是 `exit` 的时候，咱们才返回 `false`。上回写在 `run` 里面的 `if (!execute())` 这才有机会让 `shell` 正常返回零。等在外面的 `init` 就能跟着退出了。

咱们在这里写的 `true` 很容易看反。比如 `parse` 已经告诉咱们参数太长了，笔者居然还让 `execute` 返回 `true`。因为外面问的是要不要接着读下一行，没问刚才的命令有没有办成。要是把报错的地方也写成 `return false`，您一个名字多打了个字母，整个命令解释程序就结束了。

`help` 倒是完全可以另写一个程序来打印，笔者图省事就把它放在这里。咱们还没做给每个程序登记帮助文字的地方，`help` 打出来的是刚才写好的那串字，所以它不会自动跟目录同步。您以后往构建脚本里加个程序，就算忘了来这里加名字，您照样能用那个名字启动它。

`matches` 会不会把 `helpful` 也当成 `help` 呢？请您回到 `line.hpp` 看最后的 `return name_[index] == word[index];`。开头四个字母确实全对上了，可到了下标 4，您敲的 `helpful` 还有个 `f`，而 `help` 已经到了结尾的 `\0`，所以这个比较不会通过。您少敲个 `p` 也会在字符串结束的位置露出差别来。

## 其余的名字，咱们交给谁去查？

请您在 `Shell` 的右花括号和 `Shell::execute` 之间写入下面的函数。笔者让它等到孩子退出，不过暂时不打印退出码。[下一篇讲退出码](./06-status.md)时咱们还会回来改它。

```cpp
void Shell::run_child(const Command& command) {
    const long kPid = Spawn(command.name(), command.args());
    if (kPid < 0) {
        Print("unknown command or spawn failed\n");
        return;
    }
    Wait(kPid);
}
```

咱们只传了个名字和一段参数，没问 `hello` 的指令放在内存里的哪个地方。您看 `Kernel::spawn`，内核通过当前进程的 `space.string` 把两个字符串取出来，存在自己的 `name` 和 `arguments` 里面。接着就能拿 `files_.find(name)` 找到的映像去请进程表创建孩子了。就算外面传进来的是一个根本没登记过的名字，咱们也不需要另外从用户态取一份目录来遍历。

这里笔者还挺喜欢 `Command` 原来的写法。名字有自己的一小块数组，`args_` 却是借用 `line_` 里面还没动过的那段字。因为咱们在 `execute` 里直接调 `run_child`，此时 `command` 和 `line_` 都还好好地待在原处。等 `Spawn` 成功返回的时候，内核给孩子准备参数的工作已经做完了。咱们用不着把父进程里那个指针原样交给孩子，孩子在自己的地址空间里也没理由认得它。

::: warning
请您别把 `command.args()` 留在某个全局变量里，等下一回 `Read` 读完了才拿来用。那是指向 `line_` 内部的指针，咱们已经在往同一个数组里写新内容了。以后您要是想做命令历史，得在这一行还有效的时候把要保存的字节另存下来。
:::

## 创不创建进程，拿编号就能试出来

```bash
cd ~/cppos-lab/mine
cmake --build build-12 --target run
```

请您重新开机后只敲一行 `help` 和一行 `ps`。中间咱们别去运行其他程序，因为笔者想跟您对一下 `ps` 拿到的编号。

```text
cppos> help
help hello ps mem ls cat NAME write NAME TEXT test exit
cppos> ps
pid state name
1 waiting init
2 waiting shell
3 running ps
```

编号 1 和 2 的来历，咱们在本站[让 `init` 启动 `shell`](./03-init.md)的时候数过一遍。开机的头一个进程是 `init`，拿走了编号 1，它紧接着建起来的 `shell` 就是编号 2。照理说您刚才已经执行过一回 `help`，要是它也像 `ps` 那样启动了一个新进程，编号 3 岂不是已经用过了？现在拿走 3 的还是 `ps`，这跟咱们刚写的 `Print` 对上了。帮助文字是 `shell` 自己打印的，咱们没为它另建一个进程。

您再看 `2 waiting shell`，第一篇辛辛苦苦加进来的 `reading` 怎么不见了？刚才 `shell` 确实一直在读，可等咱们敲了回车，`Read` 就已经交回字节了。现在它创建了 `ps`，正停在 `Wait(kPid)` 里等孩子的退出码。您在 `ps` 打印进程表的时候去看，自然看不见 `shell` 等键盘的样子。

## 存一个也叫 help 的文件

您还记得[上一站让父进程试着改写 hello](../ch11-files/06-read-only.md)的实验吗？咱们让 `parent` 启动 `write`，给它传了 `hello denied`。内存目录没让咱们盖掉原来的程序，`parent` 也如愿等到了退出码 1。刚才您敲的 `help` 也能用，那笔者拿它当文件名行不行？咱们接着在刚才的 QEMU 里敲下面几行。

```text
cppos> write help saved
cppos> help
help hello ps mem ls cat NAME write NAME TEXT test exit
cppos> cat help
saved
cppos> helpful
unknown command or spawn failed
cppos> ls
busy cat hello init ls mark mem ps shell test write help
```

`help` 还真让咱们写进去了。因为开机挂进去的是 `hello`、`ls` 这些程序，`help` 只在 `execute` 的判断里出现，原来的目录里根本没这个名字。请您留意 `ls` 的最后一个名字，刚写进去的数据文件接在了 `write` 后面。您如果重新开机就去敲 `ls`，还没来得及建咱们这个文件，末尾就又只有 `write` 了。

那您敲 `help` 到底查的是哪一个呢？咱们到 `execute` 里看看。命令名一旦匹配上了，`shell` 自己就把帮助打印出来了，根本走不到后面的 `run_child`。可您敲 `cat help` 的时候，命令名换成了 `cat`，后面的 `help` 跟着参数进了孩子。等 `cat` 调用 `Load` 的时候，找的才是刚才存着 `saved` 的文件。

您再往下敲 `help x`，笔者这里还是打印了帮助。因为 `matches` 比较的只有命令名，咱们还没规定内置命令不许带参数。所以您敲 `exit x` 也能退出，后面的 `x` 根本派不上用场。想试的话请您留到末尾再敲，免得刚才写的文件随着关机一起没了。

## 后面的空格到底有没有留下来？

```text
cppos> write note a  b
cppos> cat note
a  b
cppos> note
unknown command or spawn failed
cppos> cat note extra
usage: cat NAME
```

请您数一下 `a` 和 `b` 之间的空格，笔者这里还是两个。外面的 `Command` 给 `write` 送去了 `note a  b`，`write` 又只拿走开头的 `note`，剩下的按字节数保存。要是咱们把每个单词都单独存成一个字符串，回头再拿一个空格去接前后的单词，您就得少一个空格了。

`cat note` 明明把内容读出来了，怎么单独敲 `note` 又说 `unknown command or spawn failed`？您到 `RamFs::find` 里面看，找到了文件就能取到它的字节和长度。可咱们要创建的是一个进程，后面还得按 ELF 的格式装进去。`a  b` 当然不是能装进去的用户程序。眼下 `Spawn` 只回给咱们一个负数，光凭它您分不清是没找到名字还是装不起来。所以笔者把报错写得长了点儿。

等您看到最后一句 `usage: cat NAME`，咱们已经把 `cat` 成功叫起来了。是 `cat` 自己从 `note extra` 里面又分出来了个 `extra`，发现除了文件名还有别的参数，才给您看用法。

## 多敲一个字母，报错的地方也换了

笔者还想请您再数一遍进程编号。咱们用 `exit` 结束刚才那一回，请您回到 Ubuntu 终端敲 `cmake --build build-12 --target run` 重新开机。这回您可以放心地按几次空行，也可以试试只敲了几个空格就按回车。看到新的提示符以后，请您顺着字母表从 `a` 敲到 `o`，下一行再把末尾的 `p` 也添上去。

```text
cppos> abcdefghijklmno
unknown command or spawn failed
cppos> abcdefghijklmnop
name or arguments too long
```

您看咱们明明挑了两个都没写过的程序名，报错的地方却不同。从 `a` 到 `o` 咱们正好敲了十五个字母，`Command::parse` 补上结尾的零就把名字的数组装满了。接着 `run_child` 真去调了 `Spawn`，只不过目录里没有这个程序。等您又添了个 `p`，整行才用了 16 个字节，离 143 个字节的上限还远，`Line` 照样交出了 `kReady`。可 `parse` 在准备放下 `p` 的时候就已经返回 `false` 了。咱们根本没去查目录。

不妨请您再敲几行。笔者这回在 `write` 后面留了两个空格，正文两头还加了一对英文双引号。您在 Ubuntu 终端里运行命令，双引号常常用来让带空格的内容成为一个参数，咱们的 `Command` 会不会也这样做呢？

```text
cppos> write  x "a b"
cppos> cat x
"a b"
cppos> write x
usage: write NAME TEXT
cppos> cat x
"a b"
cppos> ps
pid state name
1 waiting init
2 waiting shell
7 running ps
```

这回答案就在 `cat` 的输出里，双引号也让咱们存下来了。因为前面的两次解析都只把空格当分隔符，没给双引号安排什么特别的含义。等 `write` 拿到了正文，双引号已经跟 `a` 和 `b` 一起成了要保存的字节。您要是只想存下不带双引号的 `a b`，在这个 Shell 里直接敲 `write x a b` 就够了。

第二次 `write` 只给了文件名，咱们又看到了用法，接着 `cat` 读出来的仍是原来的内容。这里可别急着说是内核保护了旧内容。您打开 `user/commands/write.cpp`，这回 `file.args_size()` 的值是零，程序在调用 `Save` 以前已经返回了。跟上一站真的让内核拒绝写入，走到的地方不一样。

现在咱们再来数一数。空行没走到创建孩子的 `run_child`，十五个字母的名字没建成功，十六个字母的名字连 `parse` 都没过。后面两次 `write` 和两次 `cat` 却都建成了，哪怕有一次只打印了一句用法，也用掉了一个编号。所以最后 `ps` 拿到了 7。请您再看那次打印用法的地方，跟在 `Print` 后面的明明还有一句 `return 1;`，可是串口怎么没告诉咱们这个 1 呢？

请您敲 `exit` 回 Ubuntu，咱们下一篇[把 Wait 交回来的数打印出来](./06-status.md)。

<ReferenceCard title="参考文献">
<ReferenceItem :id="1" author="GNU Project" title="Bash Reference Manual: Shell Builtin Commands" url="https://www.gnu.org/software/bash/manual/bash.html#Shell-Builtin-Commands" />
</ReferenceCard>
