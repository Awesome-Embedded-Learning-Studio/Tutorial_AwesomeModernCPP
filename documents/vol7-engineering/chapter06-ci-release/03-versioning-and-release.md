---
title: "版本管理与发布"
description: "前两篇把 workflow 读进眼里，本篇看发布怎么落地：deploy.yml 推到 main 就把站点发上 Pages，pdf.yml 的 publish job 按草稿、核对、转正的顺序把整集 PDF 发成滚动的 Release，27 个 tag 与 pdf-latest 撑起版本序列，package.json 的 0.10.0 与 tag 序列不同步、没有 CHANGELOG 文件这些仓库实况也如实交代"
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
reading_time_minutes: 20
prerequisites:
  - "vol7 ch06 02: 以本仓库的 workflow 为案例"
  - "vol7 ch06 01: GitHub Actions 基础"
  - "vol7 ch05 03: 格式化与自动化"
related:
  - "GitHub Actions 基础"
  - "以本仓库的 workflow 为案例"
  - "覆盖率与嵌入式测试"
current_status:
  title: 正在进行打磨
  detail: 现在是LLM写好的初级稿件，引入是为了初步公开 + 希望收集反馈
  variant: polishing
---

# 版本管理与发布

[《以本仓库的 workflow 为案例》][case]把六份文件的组织方式过了一遍，收尾给本篇留了两个方向：提交怎么切版本，构建好的产物怎么发出去。这两件事本篇接住，材料还是咱们仓库自己的家底：deploy.yml 的发布链，pdf.yml 里 publish job 的发布段，git 里的 tag，外加 package.json 里那个 version 字段。

语法层的零件您在[《GitHub Actions 基础》][basics]都过过手，name、on、jobs 这些字段的读法本篇不再重复，咱们看的是配置里做出来的决定：发布靠什么触发，发布以前查什么，发出来的东西放在哪里，版本号记在哪个文件里。

发布值得单独占一篇，道理在出错面上。检查挂了，PR 拦在仓库里，影响停在评审桌上。发布出去的东西，读者已经拿着了，发错的表现不在您的终端里，在别人的下载页上。publish job 里那一层层核对，全是冲着一个要求去的：发出去的必须是完整的一套，来源对得上。咱们把这道要求摆在明处，后面每个步骤都能对上它。

## 发布在本仓库的两张面孔

发布在本仓库有两种走法，咱们叫它两张面孔。一张是站点：deploy.yml 守着 push 到 main 这个事件，提交一进主干，构建与部署自动接力，几分钟后 Pages 上的站点就是新的，中间不需要任何人点头。

另一张是 PDF 整集：pdf.yml 的 publish job 等人来点，咱们手动触发、勾上发布参数、书选 all，条件凑齐才开跑，跑完把整套 PDF 发成 GitHub 上的一次 Release。

两种走法在[第 1 篇][basics]交代过的 CD 术语里各有一个位置：站点这边每次合入都自动上线，不用人点头，属于持续部署那一档。PDF 这边什么时候发、发哪些书，由维护者手动定，属于按需的版本化交付。术语归术语，咱们落到配置上对照着看最清楚：

| | 站点 | PDF 整集 |
|---|---|---|
| 文件 | deploy.yml | pdf.yml 的 publish 段 |
| 触发 | push 到 main，自动 | 手动带参数，条件齐了才跑 |
| 去处 | GitHub Pages，永远最新 | GitHub Release，挂在 pdf-latest 名下 |
| 版本观 | 只认最新一版 | 每一版带哈希清单，可核对 |

表里两列的差别，下文一段段展开。两张面孔要的权限也不同，站点那组是 pages: write，PDF 这组是 contents: write，讲到各自的 job 时咱们再对。

两张面孔交付的口径不一样。站点这边的版本观是只认最新：Pages 的地址永远是最近一次部署的样子，读者想回昨天的站点，Pages 这边没有给这样的入口。PDF 这边走的是版本化交付：整集产物跟一个 tag 绑在一起，Release 页上写得清这版源码对的是哪个提交，核对文件用的哈希清单也备好了。

两类动作在仓库里各占一份文件，触发与组织的道理[第 2 篇][case]讲过了。本篇把镜头推近，看的是发布动作本身：从一次提交到读者手里，中间经过哪几道关，每一道拦的是什么。

## 推一次 main，站点那边发生什么

您把一个提交合进 main，GitHub 收到 push 事件，deploy.yml 开跑。它的头两行注释交代了自己的身份，咱们摘出原文件第 3 到 4 行，跟仓库逐字一致：

```yaml
# 推到 main 即自动构建,产物作为一次性 artifact 部署到 GitHub Pages(不提交进任何分支)。
# 首次使用前:仓库 Settings → Pages → Source 必须选「GitHub Actions」(非 Deploy from a branch)。
```

咱们把这两行注释念一遍。头一行说产物的去处：构建出来的站点文件打成一份一次性的 artifact 交给 Pages 部署，不提交进任何分支。git 的历史里因此找不到站点产物，主干保持干净，代价是您想在 git 里翻某一天站点的产物文件，翻不到，Pages 那边只存着当前上线的版本。

第二行是开关的说明：您在别的仓库复刻整条链，仓库设置里 Pages 那一页的 Source 要选 GitHub Actions，注释里写了非它不可，部署起不来的时候您记得回来查这一项。

运行的样子您在 Actions 页签里能看见：Deploy VitePress 这个名字列在 workflow 列表里，点进去是历次运行，每次运行底下 build 与 deploy 两个 job 排在一起，哪次跑成、哪次挂了，状态一眼可辨。咱们讲的是配置里的机制，页面上什么样，您跑一次就有直观的印象。

接下去是干活的部分。build 这个 job 的十个步骤[第 2 篇][case]贴过全文，咱们不重贴，轮廓一句话：装环境、恢复构建缓存、跑 pnpm build 把站点编出来，收尾一步把产物打包上传，摘出原文件第 68 到 71 行：

```yaml
      - name: Upload artifact
        uses: actions/upload-pages-artifact@v3
        with:
          path: site/.vitepress/dist
```

artifact 这个词[第 1 篇][basics]没细讲，咱们补在这里：它是 Actions 存放与传递运行产物的机制，构建出的文件交给 GitHub 保存，挂在那次运行的页面上，跨 job 交接靠的就是它。

build 与 deploy 是两台各自独立的机器，build 造出来的站点文件直接搬到 deploy 的机器上搬不动，artifact 就是两个 job 之间交接产物的方式。上传的是 VitePress 构建产物的目录，刚上传的产物在这个 job 里只算打包完成，真正发出去的活归下一个 job，咱们摘出原文件第 73 到 82 行：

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

这十行[第 2 篇][case]从组织角度讲过，这里它换个身份出场，是发布链的最后一环。needs: build 把顺序定好，构建没跑成，部署一步都不动。deploy-pages 拿到上一步打包的 artifact，把它部署到 Pages，跑完把页面地址写进 environment 的 url，您在 Actions 页签里点开这次运行就能看见地址，直通线上的站点。

整条链的失败路径咱们也顺一句：build 里任何一步挂了，needs: build 就把 deploy 拦住，部署一步不动，Pages 上线的还是上一次成功的产物。

这一点咱们可以放心：站点不会因为一次失败的构建下线，坏掉的版本也没有机会上去。

发布这类动作还有一层排队的事，咱们看第 16 到 19 行：

```yaml
# 同一时间只跑一个部署,排队中的不取消,保证最新一次一定部署成功
concurrency:
  group: pages
  cancel-in-progress: false
```

concurrency 在[第 1 篇][basics]见过名字，这里的用法值得咱们慢慢念。group: pages 给部署定了队名，同名的运行排进同一条队，队里同一时间只放一个在跑。

您要是两分钟里推了三个提交，三个部署就在同一条队里依次上场。cancel-in-progress: false 说的是排着的那些不取消，注释把理由写明了，保证最新一次一定部署成功：排队的每个都会轮到，轮完最后一轮，Pages 上线的就是最新提交的站点。

on 里还挂着 workflow_dispatch 的口子，[第 1 篇][basics]讲过，不推代码也能手动补跑，部署卡住的时候您从页签里点一次，走的就是这个入口。

站点面孔的版本观，咱们看到这就齐了：只认最新，没有历史版本可以回看，站点永远等于主干当前的样子。想回头翻某一版，那是 PDF 那边的事。

## 把整集 PDF 发成一次 Release

Release 是 GitHub 给仓库准备的发布页，官方文档的说法，它把软件连同发布说明、可下载的文件一起打包给读者，底座是 git 的 tag。咱们仓库的用法不用去别处找例子，pdf.yml 的 publish job 就是实物。

这个 job 从原文件第 304 行起，一直到文件尾，将近四百行，是六份 workflow 里最长的单个 job。长度本身就是信号：公开发布的每一步都要能核对、能恢复、能撤。本篇挑主干讲，全貌在原文件里。publish job 里的步骤，咱们照原文件的顺序列一张地图，步骤名都是原文，您读原文件时拿它当路标：

- Setup Node.js，装 Node 运行时。
- Refuse a stale default-branch build，源头自查，拒绝过期构建。
- Download every book from this run，把书从 artifact 里收回来。
- Assemble and verify the complete Release set，装配核对，算哈希，备齐清单。
- Prepare a recoverable Release candidate，清残局，建草稿。
- Upload only missing assets，只传缺的附件。
- Verify the complete remote candidate set，对远端逐个核对。
- Finalize the rolling Release，挪 tag，转正草稿。
- Remove a failed candidate without touching the previous set，失败时撤掉候选。
- Remove superseded owned assets，跑成后摘掉被顶掉的旧资产。

十步里前四步是备料，中间三步是发布本体，末尾三步管收与撤，咱们本篇就按这个顺序往下讲。

publish job 的声明段[第 2 篇][case]摘过那十行，needs 挂着 plan 与 build 两个上游，if 卡着手动触发、勾了发布参数、书选 all 三个条件，permissions 写的是 contents: write。咱们从声明往后走，看它开跑之后做了什么。

声明段里还有两处，咱们补在这里。timeout-minutes: 30 给整个 job 设了三十分钟的期限，超时判失败，发布不该无限等下去。

env 这一行咱们补一句：job 级写了 <code v-pre>GH_REPO: &#36;{{ github.repository }}</code>，步骤里的 gh 命令靠它认得自己在哪个仓库干活，到了具体步骤，再由 <code v-pre>GH_TOKEN: &#36;{{ github.token }}</code> 把凭据递进去。gh 是 GitHub 官方的命令行工具，六份 workflow 里拿它干活的只有 pdf.yml，查仓库状态、发 Release 都是它在做，仓库名与令牌都是运行时由 GitHub 递进来的，配置里不存明文。

头一道是源头自查，咱们摘出原文件第 322 到 339 行：

```yaml
      - name: Refuse a stale default-branch build
        id: source
        env:
          GH_TOKEN: ${{ github.token }}
          DEFAULT_BRANCH: ${{ github.event.repository.default_branch }}
        run: |
          set -euo pipefail
          current_sha="$(gh api "repos/${GITHUB_REPOSITORY}/git/ref/heads/${DEFAULT_BRANCH}" --jq '.object.sha')"
          if [[ "$current_sha" != "$GITHUB_SHA" ]]; then
            echo "Refusing to publish stale revision $GITHUB_SHA; ${DEFAULT_BRANCH} is now $current_sha." >&2
            exit 1
          fi
          source_date="$(gh api "repos/${GITHUB_REPOSITORY}/commits/${GITHUB_SHA}" --jq '.commit.committer.date')"
          [[ "$source_date" =~ ^[0-9]{4}-[0-9]{2}-[0-9]{2}T ]] || {
            echo "Could not determine the source commit date: $source_date" >&2
            exit 1
          }
          echo "source_date=$source_date" >>"$GITHUB_OUTPUT"
```

这一步的名字直译过来，是拒绝过期的默认分支构建。读它的办法跟[第 1 篇][basics]教的一样，run 底下是 shell：gh api 查默认分支此刻指向的提交 SHA，跟本次运行对应的 GITHUB_SHA 对，两边不一样就 exit 1，整个 job 到此为止。什么时候会不一样？发布是手动点按钮触发的，点下按钮到 job 真正开跑，中间可能隔着排队，这期间要是有人又往 main 推了提交，默认分支的头就往前走了，本次构建用的源码成了旧版。旧源码排出来的 PDF 要是发了出去，读者拿到的就跟仓库当前的样子对不上。真对不上的那次运行，页签里能看到拒绝的原因，脚本把一句话写进了错误输出，哪边是旧 SHA、默认分支现在在哪，都印在里面。这道检查拦下的就是发旧版这件事。

exit 1 的分量[第 1 篇][basics]交代过：退出码非零，步骤失败，job 跟着失败，后面的步骤与下游全部跳过。检查要真的拦得住，靠的就是这套退出码机制，格式化那一篇咱们已经见识过一回。

这道源头自查在 publish 里，plan 那边还有一道预检，[第 2 篇][case]提过：勾了发布参数的话，书必须选 all、语言必须是中文、触发必须在默认分支上。两道各查各的层面，plan 查的是参数配得对不对，publish 查的是源头对不对得上，咱们两层都要过。

参数是表单里填的，源头是仓库里实际发生的，表单没错不代表 main 没动过，所以这两道检查咱们都得留着。

对得上就接着走，脚本顺手查了本次源提交的提交时间，存进 outputs，咱们后面拼文件名时会用到它当日期。

往下的下载也有讲究。build 那一段把每本书传成 artifact 时，名字带着 pdf 前缀、语言与提交 SHA，publish 这边按同样的模式匹配，上一轮留下的、别的运行传的，都对不上模式。outputs 是 job 之间的交接处，[第 2 篇][case]讲过，expected_books 与 expected_count，就是 plan 留给这里交接的，咱们到这一步按名字取用。

往下是把书凑齐。所有 PDF 从本次运行的 artifact 里下载回来，收到的只会是这一次运行产出的书。计划 job 给的名单列着该有几本、都是哪几本，装配的脚本逐个对名字，咱们摘出原文件第 405 到 416 行：

```yaml
          const expectedNames = expectedBooks.map((book) => `${book}-${language}-${dateStamp}-r${runNumber}.pdf`).sort()
          const pdfSources = walk('release-input').filter((path) => path.endsWith('.pdf'))
          const sourceByName = new Map()
          for (const source of pdfSources) {
            const name = basename(source)
            if (sourceByName.has(name)) throw new Error(`Duplicate PDF asset: ${name}`)
            sourceByName.set(name, source)
          }
          const actualNames = [...sourceByName.keys()].sort()
          if (JSON.stringify(actualNames) !== JSON.stringify(expectedNames)) {
            throw new Error(`Release set mismatch\nexpected: ${expectedNames.join(', ')}\nactual: ${actualNames.join(', ')}`)
          }
```

expectedNames 是按计划拼出来的应到名单，actualNames 是从 artifact 里实际收到的名单，两个名单排完序整个比较，差一本、多一本、重一本都过不去，直接 throw。发出去的是一整套，凑不齐就不发，这是咱们认定的 publish 底线。

凑齐了还要备料，每本 PDF 都算出 SHA-256 哈希，连同两份元数据一起备好，咱们摘出原文件第 436 到 439 行：

```yaml
          const checksums = `${books.map(({ name, sha256 }) => `${sha256}  ${name}`).join('\n')}\n`
          const checksumsHash = createHash('sha256').update(checksums).digest('hex')
          const checksumsName = `SHA256SUMS-${language}-${shortRevision}-${checksumsHash}.txt`
          writeFileSync(join('release-assets', checksumsName), checksums)
```

SHA256SUMS 是一份逐行对着哈希与文件名的清单，文件名里带着语言、源提交的前 12 位和清单自身的哈希，内容换个字名字就跟着换，咱们核对时对的就是它。

还有一份 manifest，JSON 格式的清单，里面记着 tag 叫 pdf-latest，源提交的完整 SHA，生成时间，还有每本书的文件名、字节数与哈希。读者拿到文件想核对，拿 SHA256SUMS 逐行对哈希就行。想弄清楚手里是哪一版，manifest 里写得全。

manifest 里还带着一个 schemaVersion 字段，值是 2，原文件里那行注释记着来历：books 的命名方式从内容寻址换成了可读的日期加运行号，清单格式跟着升了一版。格式会变，字段里带着版本号，咱们写工具读清单时就按它分辨规则。

东西备齐，发布开始，方式值得咱们多看两眼，摘出原文件第 482 到 490 行：

```yaml
          if ! gh release view "$RELEASE_TAG" >/dev/null 2>&1; then
            gh release create "$RELEASE_TAG" \
              --target "$GITHUB_SHA" \
              --draft \
              --title 'PDF books (rolling)' \
              --notes 'Complete offline PDF set. Use the attached manifest and SHA256SUMS file to verify revision and content.' \
              --latest=false
            echo true >"$created"
          fi
```

头一个分支处理的是上次发布留下的残局：pdf-latest 这个 Release 要是存在、还停在草稿状态，说明上一轮发布半路断了，草稿连 tag 一起删掉，--cleanup-tag 干的就是这件事。然后看 Release 在不在，不在就新建，咱们把参数一个一个念：--target 指定 tag 落在哪个提交上，--draft 建出来的是草稿，标题写的是 PDF books (rolling)，--notes 里那句话是给读者的核对指引，--latest=false 是另一层意思，这次发布不去占仓库的 latest 位子。

草稿这一步是整段流程里咱们认为最讲究的设计。发布要从下载、上传、核对一路走完，中间任何一步都可能挂。草稿状态的 Release 不进公开的 Releases 列表，workflow 自己的注释把转正那一步叫 visibility commit，可见性是转正那一刻才提交的。挂在中途，读者看到的还是上一套完整的 PDF，半成品没有机会露面。

这一步还往临时目录写了两个小文件，一个记这次是不是新建的 Release，一个记哪些附件上传成功。后面失败的清理步骤靠它们判断边界，咱们到那时就见着用处：该撤的是本次的候选，上一套完整的不能碰。

转正以前还有一道与开头同思路的检查：再查一次默认分支的头，跟本次 GITHUB_SHA 对，发布期间 main 又往前走了的话，本次候选整体作废，job 报错收场。检查过了才动 tag，咱们摘出原文件第 596 到 624 行：

```yaml
          if gh api "repos/${GITHUB_REPOSITORY}/git/ref/tags/${RELEASE_TAG}" >/dev/null 2>&1; then
            # A transport error can happen after GitHub has applied a write.
            # Always read back the durable state instead of trusting only the
            # command exit status; the failure cleanup uses the same rule.
            gh api --method PATCH \
              "repos/${GITHUB_REPOSITORY}/git/refs/tags/${RELEASE_TAG}" \
              -f sha="$GITHUB_SHA" \
              -F force=true >/dev/null || true
          else
            gh api --method POST \
              "repos/${GITHUB_REPOSITORY}/git/refs" \
              -f ref="refs/tags/${RELEASE_TAG}" \
              -f sha="$GITHUB_SHA" >/dev/null || true
          fi
          committed_sha="$(gh api "repos/${GITHUB_REPOSITORY}/git/ref/tags/${RELEASE_TAG}" --jq '.object.sha')"
          [[ "$committed_sha" == "$GITHUB_SHA" ]] || {
            echo "Rolling tag did not commit the candidate: expected=$GITHUB_SHA actual=$committed_sha" >&2
            exit 1
          }

          if [[ "$CREATED" == "true" ]]; then
            # Publishing the already-complete draft is the visibility commit.
            gh release edit "$RELEASE_TAG" --draft=false --latest=false || true
            is_draft="$(gh release view "$RELEASE_TAG" --json isDraft --jq '.isDraft')"
            [[ "$is_draft" == "false" ]] || {
              echo 'The complete Release candidate is still a draft.' >&2
              exit 1
            }
          fi
```

这一段是滚动的核心，咱们顺着念。tag 已经存在就走 PATCH，把 pdf-latest 的指向改到本次提交，force 打开。不存在就 POST 建一个新的 tag ref。动完不撒手，立刻读回来核对，读回来的 SHA 不是本次提交就报错，注释里那句 transport error 的提醒说的是网络层可能有假失败，读回来的持久状态才算数。

CREATED 是前一步记下的标记，这次新建的 Release 才走草稿转正，--draft=false 一改，Releases 列表里它就出现了。Release 本来就公开的，这一轮只挪 tag，附件与说明都不动，读者看到的入口始终是同一个。

顺序在这里是有讲究的：tag 挪到哪，读者认到的“最新”就在哪，所以 tag 被安排在流程的末段，附件传完、哈希核完、草稿齐备，才轮到它动。动之前再对一次默认分支，动之后立刻读回来确认，两头都卡住，中间这几步才敢放手做。

挂掉与跑成各有一道清理。失败清理步骤的名字写得很直白，Remove a failed candidate without touching the previous set，撤掉本次的候选，上一套完整的原样留着。前一步记下的两个小文件在这里派上用场，咱们撤什么、留什么，按记录来。

跑成之后的收尾叫 Remove superseded owned assets，把被这一轮顶掉的旧资产从 Release 上摘下来，读者打开页面时看到的，始终是最新一整套。

落点：permissions: contents: write 为什么必须给，到这里咱们就看得明白了，发 Release、动 tag、传附件、删附件，全是往仓库内容里写的动作，跟 deploy.yml 那组 pages: write 是两回事，各配各的用途。

## tag 的实践：v0.x.y 序列与滚动的 pdf-latest

发布这层还垫着 git 自己的概念，咱们把 tag 补齐：tag 是 git 里的名字，指向某个提交。分支跟着开发往前走，tag 定在原地不动，等于给仓库历史的某个时刻做了记号。Release 底下垫的就是 tag，官方文档也提醒过，tag 与 Release 可以在不同的时间点各自创建，两者的日期不必然一致。

仓库的 tag 实况，咱们拿 2026-12-01 的扫描说话：一共 27 个。列表的前十个摘下来：

```text
v0.14.0
v0.13.0
v0.12.0
pdf-latest
v0.11.0
v0.10.0
v0.9.0
v0.8.1
v0.8.0
v0.7.2
```

除开 pdf-latest，其余的都走 v0.x.y 三段式，如今走到 v0.14.0，咱们往下翻还能数到 v0.7.2、v0.7.1 这样的号。

第三段也动过，v0.8.1 对 v0.8.0，就是补丁位的修正。您想列自己仓库的 tag，git tag 一敲就有。

GitHub 仓库页面上，Releases 与 Tags 是两个并排的入口，前者列发布，后者列 tag，官方文档把它们放在同一篇里讲，正是因为 Release 挂在 tag 上，您翻 tag 列表，也是找版本的一条路。

tag 在命令行里的样子，咱们摆几个最常用的：

```sh
git tag                      # 列出全部 tag
git checkout v0.14.0         # 把工作区切到某个版本的源码
git tag -a v0.15.0 -m "..."  # 打一个带说明的 tag
git push origin v0.15.0      # tag 不跟着分支的 push 走，要单独推
```

git checkout 加 tag 名，工作区就停在那一版的源码上，想看某个版本仓库的文件是什么样，这是最快的路。打 tag 的命令里 -a 与 -m 配套，-a 建的是附注 tag，git 为它单独存一条说明对象，记着打 tag 的人与时间。不带 -a 建的是轻量 tag，只是一个指向提交的指针。仓库这 27 个各属哪种，git cat-file -t 加 tag 名就能分辨，本篇不逐个验，您管自己的仓库时用得上。

checkout 到 tag 之后有一点要交代：您处在分离头指针的状态，git 自己会在命令行里提示，这时改了东西想留下，就得建一个分支接住。看代码用 tag，改代码回分支，这个习惯能省掉不少糊涂时刻。

pdf-latest 是 27 个里唯一不按 v 开头的，它就是 publish job 里那个 RELEASE_TAG。别的 tag 建了就不挪，它是滚动的：每轮发布跑成，finalize 里 PATCH 的就是它，指向被改到最新的提交上，咱们可以把它理解成“永远指着最新发布”的名字。

用途是给读者一个不变的入口，不用记最新版本是 v0.14.0 还是别的什么，Releases 页上认准 pdf-latest，您拿到的就是最新一整套 PDF。

滚动是有代价的，tag 会动，它给的就不是一个永久的承诺。[第 2 篇][case]贴过 pdf.yml 的并发控制段，注释把理由写在原文里，一个旧而慢的发布运行，不能在一次新运行之后把滚动 tag 往回挪。咱们想一个迟到的场景：旧 run 排在队外迟迟进不来，等它动手去挪 tag，pdf-latest 就被往回搬，读者照着它拿到的成了旧的一套。所以发布运行从排队那一步就共享同一条队，迟到的旧 run 进不了场，细节[第 2 篇][case]讲过，这里不重展开。

版本号还住在另一个地方，咱们把 package.json 的第 3 行摘出来：

```json
  "version": "0.10.0",
```

0.10.0 对着 tag 序列里的 v0.14.0，两边对不上。这不是疏漏，package.json 的 version 是站点工程自己的 npm 版本号，管的是 VitePress 工程自己的迭代，依赖升级、构建调整都会推着它走。发布版本的序列住在 tag 里，另有自己的节奏。两套数字各走各的，看仓库版本的时候您得认清楚问的是哪一套。npm 从这个字段读版本，装依赖、发布 npm 包都以它为准。咱们这个工程不发 npm 包，这个字段就只当工程自己的版本记录用。

CHANGELOG 这个词您可能在别的项目里见过，一份按版本记录改动史的文件。咱们仓库没有这样的文件，扫描当日确实不存在。每次发布改了什么，说明住在 Release 页的 notes 里，publish job 的 --notes 参数写的那句就是给读者的指引，核对版本与内容用的。历史版本的档案，git tag 列表加 Releases 页，合起来就是。

落点：版本实践的实况就是这些，发布序号与档案在 tag 与 Release 页，工程自己的版本号在 package.json，两个数对不上是实情，不是哪里写错了。咱们看版本时两边都看，不拿一个去核对另一个。

这些实况咱们都对过仓库，您复核时拿 git 与 package.json 就够。

## 发布之后，读者拿到什么

站点这边，读者打开 Pages 的地址，看到的就是最新一次部署的样子。地址就挂在 deploy job 的 environment 里，部署一完成，Actions 页签里那个 url 就是入口。

投稿的贡献者跟发布链见面最多。您投稿时，PR 上的检查挂红，合并就进行不下去，站点的发布与 PDF 的发布都轮不到出场。发布链的健全，一半是靠 PR 上那些检查守住的。

PDF 这边，读者进仓库的 Releases 页，pdf-latest 一个入口点进去，附件列表里是整套 PDF，外加 SHA256SUMS 与 manifest。哪一版、怎么核对，清单里都写着，对内容较真的读者把哈希一条条对下来，手里那版源码对应哪个提交，manifest 里也有。

核对的动作咱们落到命令上。把 Release 页的附件下载到同一个目录，进目录跑（清单文件名里带语言，中文那套是 zh）：

```sh
sha256sum -c SHA256SUMS-zh-*.txt
```

sha256sum -c 读的就是 SHA256SUMS 的格式，一行一对哈希与文件名，工具逐行算出本地文件的哈希去对，全对就逐行报 OK，有一行对不上就报失败，咱们核对附件用的就是它。

发布页把哈希清单挂在附件里，就是给这一步用的，文件名不用您改，清单自己认得。

到这里，第 6 章的主线咱们可以合起来看了：检查类的 workflow 在 PR 上把关，把关过了合进 main，站点自动上线，PDF 整集等人手动一键发版。

发布并不是故事的终点，站点自己的质量检查怎么转起来，归本章最后一篇《文档站点质量环》，按规划更新。您到[章首页][ch06-index]能看到篇目清单，咱们把那篇更新完，它就就位。

## 关于输出可复现

本篇的事实口径跟前两篇一致：贴进正文的 YAML 全部来自仓库 .github/workflows/ 原文件，逐字一致，摘出的段都标了原文件的行号，您拿原文件能对上。package.json 那一行也是逐字摘的。

工具的口径咱们顺一遍：gh 是 GitHub 官方的命令行工具，sha256sum 是 GNU coreutils 里的工具，-c 按清单核对的行为以它的手册为准，出处一并收在文末。

版本数字的口径单独交代：27 个 tag、v0.14.0、package.json 的 0.10.0、没有 CHANGELOG 文件，来自 2026-12-01 对仓库的扫描，写稿当天咱们又复核了一遍，git tag 与 package.json 您当场就能对。tag 列表的顺序照扫描原文抄录，原文没有注明排序口径，您自己列出来顺序可能不同，数字与名单不受影响。

运行层没有实测，写作环境连不上 GitHub，部署与发布的真实运行没有跑过，正文不以运行结果为事实。Release 与 tag 的一般机制出自 GitHub 官方文档，出处收在文末。pdf.yml 里草稿与转正的行为，依据是 workflow 原文与它自己的注释，咱们逐段核对过才写。

行号的复核办法也交代一句：摘段时核的是原文件当时的行号，原文件日后更新，行号会漂，对不上时以内容为准。本篇没有贴运行输出，也没有截图，发布页与 Actions 页签的样子以您仓库的实际为准。

## 配套示例

本篇的示例就是仓库自己的文件，各交代一句：deploy.yml 管站点的发布链，push 到 main 就走完构建与部署。pdf.yml 的 publish 段管版本化发布，草稿、核对、转正的顺序都在原文件里。tag 在 git 里，git tag 一敲就能列出 27 个。package.json 在仓库根，version 字段就是那个 0.10.0。您想对哪一段，回正文找行号。

想在您自己的工程里复刻，两份文件可以当模板：站点发布照 deploy.yml 的形状，触发收紧到主干，concurrency 把部署排成一条队。整集发布照 publish job 的顺序来，草稿开路、逐本核对、转正收尾，这几步各有各的用处，省掉哪一步，风险就回到读者手里。

练手可以走的地方：给自己的文档仓库配一份 deploy.yml，开通 Pages 时源选 GitHub Actions。给自己项目的整集产物配一个发布 job，草稿、核对、转正的顺序照搬。再给自己的仓库切一个 v0.1.0 的 tag 推上去，Release 页建一次发布，把附件与哈希清单挂齐。走完这几步，本篇讲的字段您就在自己的仓库里都见过一遍。

练手需要的仓库不用大，几页 markdown 的文档仓库就够咱们跑通整条链，跑顺了再往自己的 C++ 工程上搬。

## 参考资料

- [GitHub Actions 官方文档][actions-docs]，permissions、concurrency、needs 这些字段的总入口。
- [Workflow 语法参考][actions-syntax]，concurrency 的 group 与 cancel-in-progress、permissions 的逐项说明都在这一页。
- [GitHub Pages 文档][pages-docs]，deploy-pages 的动作与 Pages 源设置的官方说明。
- [About releases][about-releases]，Release 与 tag 的关系、附件与发布说明的官方条目。
- [管理仓库中的 Release][managing-releases]，草稿、编辑与删除 Release 的操作页。
- [Git 基础 · 打标签][git-tagging]，tag 的类型与操作，出自 Pro Git 开放版本书。
- [GNU coreutils 手册][coreutils]，sha256sum 与 -c 核对行为的出处。

[basics]: 01-github-actions-basics.md
[case]: 02-workflow-case-study.md
[ch06-index]: index.md
[actions-docs]: https://docs.github.com/en/actions
[actions-syntax]: https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-syntax
[pages-docs]: https://docs.github.com/en/pages
[about-releases]: https://docs.github.com/en/repositories/releasing-projects-on-github/about-releases
[managing-releases]: https://docs.github.com/en/repositories/releasing-projects-on-github/managing-releases-in-a-repository
[git-tagging]: https://git-scm.com/book/zh/v2/Git-%E5%9F%BA%E7%A1%80-Git-%E6%89%93%E6%A0%87%E7%AD%BE
[coreutils]: https://www.gnu.org/software/coreutils/manual/
