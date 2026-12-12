# 导航、旧地址与交接

本页核对读者能否从卷首页、侧栏或历史地址找到文章。篇目取舍和正文审稿归[章节正文](chapters.md)，本页只在导航或去向确认后打勾。

## 已有入口

- [x] 中文卷首页已有第 0–6 章与配置实践的入口，且源码根目录只留首页。[卷首页](../../vol7-engineering/index.md)已有通用跳读提示和 engineering_cpp 延伸阅读，逐章选读指引还待补。
- [x] 构建脚本已登记七组卷七旧章节目录到新目录的映射。[`LEGACY_DIR_RENAMES`](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/scripts/build.ts#L166-L173)和[生成函数](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/scripts/build.ts#L193-L212)是实现证据，不等于已测试全部旧链接。生成函数按新目录现有的文件名生成旧页，不会自动补上另外改过的文件名。

## 待读者验证

- [ ] 对照已审定的阅读路线细化卷首页：每章哪些可以跳、遇到什么问题再回来读。保留现有 engineering_cpp 延伸入口，核对工具基础可从 EmbedBox 接入、卷八与卷九所需前置内容能找到。若给 aex 增加后续练习入口，核实它能接到哪一篇。
- [ ] 构建并浏览卷七首页、各章首页和侧栏。从工程导论第一篇开始，核对 CMake、依赖、调试、测试、质量、持续集成、实践话题和附录的先后。已有子目录检查 `sidebar_order`，未建的日志和附录等内容归位后再补入口，核对根目录没有散落正文。
- [ ] 根据 Git 历史和有证据的已发布地址列旧路径到新路径，区分目录改名、文件改名和删掉而没有替代页。已知导论中英两边的 `02-from-code-to-delivery` 变成 `03-from-code-to-delivery`，需要覆盖旧文件名及目录别名下曾发布的组合。`practice-config/` 未登记，在确认它曾是发布地址后才补对应映射。没有等价去向的旧文章交给用户决定，不拿不相关的页面充当新地址。
- [ ] 复查中英文受影响的旧目录首页、正文链接和部署的站点前缀。打开生成的旧路径页面，核对页面跳转、canonical 链接和落地页可达。修正内部链接使用新地址，不能以源码链接检查通过代替构建产物的重定向验证。
- [ ] 给原文件拷贝器上、下两篇确认外部去向。卷七中英原文已在 [#355](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/pull/355)移除。请 engineering_cpp 维护者确认是否接收，拿到实际落点再更新延伸阅读或旧地址去向。未确认前只保留仓库入口，不写成已迁完。
- [ ] 中文稳定后核对英文镜像及导航的逐篇对应。现有英文目录缺导论第二篇和 YAML 话题，本轮只记录缺项，不提前安排翻译。等中文审完，再核对镜像新旧路由、侧栏和站内链接，同步已明确的旧文去向。

## 文档检查

- [ ] 在本地记录 frontmatter、链接、卷七质量检查与站点预览结果。全仓检查若报卷外既有问题，单独标明，只有卷七改动造成的问题归本页。

```bash
.venv/bin/python scripts/validate_frontmatter.py
.venv/bin/python scripts/check_links.py
.venv/bin/python scripts/check_quality.py documents/vol7-engineering/
```

- [ ] 在对应 PR 上核对 [Lint Documentation](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/.github/workflows/lint.yml)、[Content Quality](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/.github/workflows/content-quality.yml)和 [Build Check](https://github.com/Awesome-Embedded-Learning-Studio/Tutorial_AwesomeModernCPP/blob/main/.github/workflows/build-check.yml)的实际运行。保留运行链接，注明未触发或未覆盖的部分。合入后如果要记「已发布」，另留读者能打开的页面地址。
