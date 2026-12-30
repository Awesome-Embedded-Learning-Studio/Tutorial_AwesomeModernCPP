---
title: "过度设计"
sidebar_order: 8
---

# 过度设计

为还没出现的需求写的代码，今天就在收维护费。

- [存取一次要转发两层，换测试替身非得这样写吗？](33-interface-single-impl.md)
- [创建 Config 的链式调用里，哪一步真的创建了对象？](34-factory-of-factory.md)
- [全局单例 Logger，测试之间互相污染：去掉单例后初始化和清理交给谁](35-global-singleton-test-isolation.md)
- [文档类预留了三种扩展点，打印一行文本用到了哪几种？](36-premature-extension-points.md)
- [从 parse_csv 到解析框架：调用方到底用到了哪些选项？](37-framework-from-one-function.md)
