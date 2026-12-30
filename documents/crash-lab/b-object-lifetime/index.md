---
title: "对象生存期"
sidebar_order: 2
---

# 对象生存期

内存是没释放错的，可指向它的东西活得比它久，或者对象已经销毁了还有人接着用。咱们在这一门类里看到的案子，有的崩得干脆，有的只是悄悄读到垃圾，得靠消毒器或者运气好的 GDB 才能看出来。每案的配套代码都在仓库 `code/volumn_codes/crash-lab/` 下的独立目录里。

- [08 · 借来的字符串，主人已经走了:string_view 接了临时 string](08-string-view-dangling.md)
- [09 · 把对象归零，虚表指针也没了：memset 抹掉了头八个字节](09-memset-wipes-vptr.md)
- [10 · 谁在前面不是您说了算：全局对象的初始化顺序跟链接命令走](10-static-init-order.md)
- [11 · 析构函数里别碰别人：全局对象的析构顺序跟链接命令反着走](11-static-destroy-order.md)
- [12 · 锁还在手里，人已经跳走了:longjmp 跳过了 lock_guard 的析构](12-longjmp-skips-lock-guard.md)
