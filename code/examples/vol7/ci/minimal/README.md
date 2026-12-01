# 最小 CI 工作流示例

`hello.yml` 是一份能跑的 GitHub Actions 工作流：push 到 main 或开 PR 时触发，跑三个步骤（checkout、echo 一句、echo 三个上下文变量）。把它放进工程根的 `.github/workflows/` 目录就能用。

正文用这份文件讲 workflow 的组成部分：触发条件（on）、任务（jobs）、步骤（steps），以及 `runs-on` 与 `uses`/`run` 两种步骤形态。
