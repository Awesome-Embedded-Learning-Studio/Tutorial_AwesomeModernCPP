---
title: "第 11 站：读写自己的文件"
description: "让父进程依次启动 write 和 cat，在内存里留下一份能跨进程读取的文件，再检查保存失败后原来的字节还在不在。"
chapter: 11
order: 0
sidebar_order: 11
tags: [host, cpp-modern, beginner, 实战]
difficulty: beginner
platform: host
cpp_standard: [23]
---

# 第 11 站：读写自己的文件

咱们让 `write` 写下 `hello from RAM`，等它退出了，连它用过的内存页也收回来了，咱们再让父进程启动 `cat`。咱们只告诉 `cat` 文件名叫 `note`，它上哪儿去找刚才写的那几个字呢？

在[上一站的目录](../ch10-ramfs/index.md)里，咱们开机就能找到 `hello`，因为构建内核的时候，链接器已经把程序的内容放进去了。可是就算您把要保存的话写进了父进程，目录里也还没有 `note` 呀。咱们得在内核里给文件留点地方，等写文件的进程退出了，别的进程还能来读。等您关了模拟器，`note` 也就没了。

<ChapterNav variant="sub">
  <ChapterLink href="01-directory">目录里能放程序了，数据文件还没有地方存</ChapterLink>
  <ChapterLink href="02-storage">目录旁边开一块存储区，文件按名字保存</ChapterLink>
  <ChapterLink href="03-transfer">Save 和 Load 把字节搬进搬出</ChapterLink>
  <ChapterLink href="04-write">父进程启动 write，把参数存成文件</ChapterLink>
  <ChapterLink href="05-cat">父进程启动 cat，按字节把文件念出来</ChapterLink>
  <ChapterLink href="06-read-only">拿程序的名字存文件，目录拒绝写入</ChapterLink>
  <ChapterLink href="07-preserve">保存失败不动旧内容，再读还是原来那份</ChapterLink>
</ChapterNav>

## 从自己的工程接着做

请您在 Linux 终端里打开 `~/cppos-lab/mine`，接着上回的 C++23 工程往下写。咱们用 `build-11` 构建。您还要用到 `~/cppos-lab/source/code/volumn_codes/vol8-labs/cppos/ch11-files/` 里的两份测试。写到文件存储时咱们取 `test/ramfs.cpp`，等您写到命令参数时再取 `test/line.cpp`。

1. [目录里能放程序了，数据文件还没有地方存](./01-directory.md)。咱们改一次借给目录的字节，看看再查同一个名字会读到什么。
2. [目录旁边开一块存储区，文件按名字保存](./02-storage.md)。咱们自己分配存储位置，试着把长文件改短。
3. [Save 和 Load 把字节搬进搬出](./03-transfer.md)。您给的是用户地址，咱们得知道该查谁的页表。
4. [父进程启动 write，把参数存成文件](./04-write.md)。咱们看看文件名后面的空格到底该留几个。
5. [父进程启动 cat，按字节把文件念出来](./05-cat.md)。咱们让文件中间带个零，去串口记录里找它。
6. [拿程序的名字存文件，目录拒绝写入](./06-read-only.md)。咱们让父进程等一次有意安排的失败。
7. [保存失败不动旧内容，再读还是原来那份](./07-preserve.md)。咱们拿同一个名字做实验，把失败前后的字节逐个比一遍。

您现在还用不着往模拟器里敲命令。咱们把程序名和参数写在 `parent` 里，让它替咱们启动子进程。等到了[第十二站，写一个自己的 Shell](../ch12-shell/index.md)，您就可以在 `cppos>` 后面自己敲了。
