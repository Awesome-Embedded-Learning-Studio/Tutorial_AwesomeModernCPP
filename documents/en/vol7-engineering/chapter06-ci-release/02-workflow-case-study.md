---
title: "A case study: this repo's own workflows"
description: "Article 1 set up the skeleton; this one reads the repo's own workflows closely: build-examples.yml uses paths filtering and four jobs to lay out four build lines, deploy.yml narrows the release line's trigger to main, and pdf.yml chains plan, build, and publish in three dependent stages onto a dynamic matrix — then you design CI for your own project along these patterns"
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
  - "vol7 ch06 01: GitHub Actions basics"
  - "vol7 ch05 03: Formatting and automation: leave layout to clang-format, leave checks to exit codes"
  - "vol7 ch05 01: Static analysis: where the compiler stays quiet, clang-tidy keeps digging"
related:
  - "GitHub Actions basics"
  - "Static analysis: where the compiler stays quiet, clang-tidy keeps digging"
  - "Sanitizer: the errors that only show up when you run, caught with one compiler flag"
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol7-engineering/chapter06-ci-release/02-workflow-case-study.md
  source_hash: 48f164bc9d2bf9d67ce5c89dcc84e9565c4bde7576d21154aac33d14475d5012
  translated_at: '2026-12-29T06:42:49+00:00'
  engine: anthropic
  token_count: 5555
---

# A case study: this repo's own workflows

[GitHub Actions Basics][basics] already handed you all the parts: the three-section skeleton of name, on, jobs; the three trigger types push, pull_request, workflow_dispatch; runs-on for picking a machine; the two kinds of steps, uses and run; how to read expressions; where secrets go. You've also seen hello.yml in full, the one you practice on. Following that article's way of reading, you can work through all six of the repo's workflows — reading them is no longer the hard part.

Seeing the design is a different matter. When we pick up a real workflow, reading every line is only the start; the design decisions hide between the lines: why four build lines go into one file instead of being split into four, why the paths filter is written twice under two different events, why the release gets its own file with only one trigger. Reading line by line can't answer any of that. We have to take the file's whole organization and weigh it against what the project needs. That's what this article does. The material is still the repo's own six files, and the depth moves from what each line is to why it's laid out this way.

We pick three for the deep read, going in the order they appear. build-examples.yml, 246 lines, one workflow laying out four build lines, and the resource-saving paths design lives on it too. deploy.yml, 82 lines, the full shape of a release line. pdf.yml, 700 lines, the longest of the six, where the plan, build, and publish three-stage dependency chain and the dynamic matrix both live. lint.yml and content-quality.yml were quoted and explained in article 1, so we won't redo them; they'll take their places in the six-file summary table later. build-check.yml was also quoted in full in article 1, and deploy's build section shares its source, so we can use it for comparison.

Together the six add up to a plan that divides labor by responsibility, and it folds into one sentence: verification hangs off PRs, release hangs off a push to main, heavy work hangs off manual triggers plus filters. That sentence sounds abstract right now; once we've read the three in depth, every word will have an example behind it, and we'll have grounds to look back at the summary table.

## build-examples.yml: one workflow, four build lines

Let's start with the trigger design. build-examples.yml handles compile verification for all the repo's C++ examples, and it's heavy work: four jobs, four machines, not cheap to run. Its on is far pickier than lint.yml's. Here's the opening section, lines 1 to 19 of the original file, word-for-word from the repo:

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

The paths list has four entries; let's put a name to each:

- code/** covers every example project.
- scripts/build_examples.py is the build script itself.
- build-examples.yml is on the list too, so a config change triggers it as well.
- third_party/libestdx is the STM32 submodule.

Put together, the four mean: if a change lands on none of the example code, the build script, the workflow itself, or that submodule, this workflow doesn't lift a finger. Push ten docs-only commits in a day and it sits quietly, leaving machine time for other checks. In article 1, when we looked at content-quality.yml's paths, we said each file minds its own range; this is the other half: a doc change wakes the doc checks, a code change wakes the code compile, and the two don't visit each other.

Look closer and you'll find pull_request and push each carry an identical paths list. Why write it twice? paths hangs under the event, and each event filters on its own. The one under pull_request guards the gate before merge; the one under push guards main, so a change pushed straight to main without a PR can't slip past the filter either. branches: [main] appears only under push; pull_request doesn't restrict the target branch, meaning any PR that touches these four kinds of files, whether or not it points at main, brings out all four build lines. How wide to cast is a design choice: lint.yml only counts PRs aimed at main, while here it's open, because example compilation is about whether the code itself compiles, and the source branch doesn't change the result.

workflow_dispatch sits at the top, the opening left for manual reruns; article 1 covered how it works, so we won't repeat it here.

Past the trigger is jobs, four of them lined up; let's put them in a table and name them:

| job | runs-on | line it covers |
|---|---|---|
| build-host | ubuntu-latest | host line, Linux build |
| build-host-msvc | windows-latest | MSVC line, Windows |
| build-host-mingw | windows-latest | MinGW line, GCC on Windows |
| build-stm32 | ubuntu-latest | STM32 cross-compile line |

One trigger starts four machines at once. Linux and STM32 cross-compilation run on Ubuntu machines, and the two Windows lines each take a windows-latest. If a line fails, the failure is recorded under that line's name, kept separate. Article 1 gave their names; here we match runs-on to each.

Of the four lines, host is the plainest. We quote it in full, lines 21 to 51 of the original file, still word-for-word:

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

Let's walk through the four steps. Checkout pulls the code in — an old friend. Install build tools uses apt to install cmake, g++-14, ninja-build, and ccache, then uses update-alternatives to point gcc, g++, cc, and c++ at version 14 by default; the compiler version for the build gets fixed right here. Cache ccache stores the compile cache; the key carries github.run_id, so each run gets a new key, and restore-keys falls back on the ccache-host- prefix, so whatever matches gets reused. You've seen the shape of a main key plus prefix fallback in build-check.yml; the key's contents are designed per purpose — that one keys on the commit, this one on the run. The closing Build host examples has only three lines: set the cache directory, create it, run scripts/build_examples.py --host.

Let's pause on that last step. In most workflows with example jobs, you won't see the example project's compile command at all; the whole job of orchestration is handed to the build script in the repo, and the CI file only sets up the environment and calls the script. That's a common technique in long workflows: keep the config layer thin, let the logic sink into the script, so changing build logic doesn't touch the workflow and changing the workflow doesn't require knowing build details. The cost is one extra hop when debugging — you have to go looking for logs in the script's output.

We won't go section by section through the other three lines; a sentence each. The MSVC and MinGW lines run on Windows and each carry a compile cache, sccache for MSVC and ccache for MinGW, and both lines' env has CPM_SOURCE_CACHE, which caches the dependency libraries' source. Their comments record historical numbers: the MSVC line had no cache at first and rebuilt all 147 projects in full on every PR; adding the cache is what pushed that repeated work down. The STM32 line's Checkout carries submodules: recursive, and third_party/libestdx in paths is there for it — the two match up. The compiler details themselves belong to the build-and-environment articles at the start of the volume; "Compiler Options" and "Cross-compilation and CMake" are both in that group. Chapter 1 is about build and CMake itself, and in the site sidebar it's called CMake Fundamentals. How the example projects are arranged belongs to each example directory; this article only looks at how CI lays out the lines.

Here's the landing point: one workflow handles multi-environment verification for one class of task. The example code changes, four lines start together, Linux and two Windows and STM32 cross each verify their own, and if any one fails, the PR is stopped before merge, and a commit pushed straight to main gets marked failed too. The motivation written in the MinGW line's comments is a difference at the linking layer: a library that links by default on Linux needs an explicit link under MinGW on Windows, so it has to be exposed in CI early. The paths filter fences the heavy work into the changes that should run it, and the four jobs give the four environment classes a machine each; only looking at both ends together gives you the full resource-saving design.

## deploy.yml: the shape of a release line

While `build-examples.yml` does much of the verification work, `deploy.yml` gives us an example of a release workflow. Its 82 lines publish the built site to GitHub Pages. Here are lines 1–19, covering triggers, permissions, and how deployments queue up:

```yaml
name: Deploy VitePress

# Build on every push to main and deploy a one-off artifact to GitHub Pages without committing it to any branch.
# Before the first run, set Settings → Pages → Source to “GitHub Actions” (not “Deploy from a branch”).
on:
  push:
    branches:
      - main
  workflow_dispatch:

permissions:
  contents: read
  pages: write
  id-token: write   # Required for deploy-pages to verify the deployment source via OIDC

# Run one deployment at a time. Keep queued runs so the latest deployment goes through.
concurrency:
  group: pages
  cancel-in-progress: false
```

on has only two event types: push to main, plus manual workflow_dispatch, no pull_request. Against the division of labor article 1 set up, it's clear: verification hangs off PRs, so code is stopped before it merges. Release hangs off push, so it ships only after the code reaches the mainline. Site verification at the PR stage is not its job — that belongs to build-check.yml. deploy's comments state that both sides use the same build-cache rules; that article quoted the file in full, so we don't need to repeat it. Release recognizing only the mainline is the release line's first shape constraint.

The permissions section is a spot article 1 didn't go into; let's fill it in. It declares permissions for the whole workflow. contents: read grants read-only access to the repo. pages: write and id-token: write, those two, are the authorizations the release needs. The comment spells out what id-token is for: deploy-pages verifies the deployment's origin through OIDC, and it's required. We won't unpack OIDC (OpenID Connect, a protocol for verifying identity with short-lived credentials); pointing at its place is enough: the credentials the release uses are short-lived credentials exchanged at runtime according to the declaration, no long-lived token is stored in the config, and you won't find a single secrets reference anywhere in the YAML. The principle from article 1 takes a different form here: what can be public goes in the YAML, the sensitive part goes to GitHub's machinery, and the config keeps only the declaration.

concurrency is another new face; in plain words it's a queue: only one deployment runs at a time, later ones wait in line, and queued ones are not cancelled — the reason in the comment is to make sure the latest one definitely deploys successfully. Without this layer, two pushes close together would have two deployments going at once, and who overwrites whom comes down to luck. group: pages is the queue's name; runs with the same group line up in the same queue.

Under jobs there are two, build and deploy. We quote the build job in full, lines 21 to 71 of the original file; its steps match build-check.yml's and can be compared side by side:

```yaml
jobs:
  build:
    runs-on: ubuntu-latest
    steps:
      - name: Checkout
        uses: actions/checkout@v4
        with:
          fetch-depth: 0   # lastUpdated: true requires the full Git history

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
          # Cache by commit and reuse volumes by fingerprint, just as in build-check.yml.
          key: vitepress-build-v2-${{ runner.os }}-${{ github.sha }}
          restore-keys: |
            vitepress-build-v2-${{ runner.os }}-

      - name: Setup Pages
        uses: actions/configure-pages@v5

      - name: Build
        run: pnpm build
        env:
          NODE_OPTIONS: --max-old-space-size=6144   # Parallel volume builds still need a large heap to avoid OOM errors
          BUILD_CONCURRENCY: 8

      - name: Upload artifact
        uses: actions/upload-pages-artifact@v3
        with:
          path: site/.vitepress/dist
```

Ten steps, quick pass: check out, install Python, create the venv, install pnpm, install Node, install dependencies, restore the build cache, configure Pages, run pnpm build, upload the artifact. Compared with build-check.yml, the environment setup and the build-cache rules are the same on both sides, as the comment states. The difference is after restoring the cache: build-check is done when the build finishes, while deploy configures Pages, builds, and packages site/.vitepress/dist for upload, all the way to publishing. Here's the deploy job, lines 73 to 82 of the original file:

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

needs: build is the new part: it declares a dependency, so deploy only starts once the build job has succeeded. If build fails, deploy is skipped outright. Article 1 said multiple jobs run in parallel by default without waiting for each other; needs is what turns not-waiting into waiting for it. The two environment lines expose the deployment environment and the page URL; url references the address the deploy step produces (the step has id: deployment, and deploy-pages puts the page URL in its outputs when it finishes), and we can click straight into it on the Actions tab to see the result.

The release line's trigger is narrowed to the mainline, the artifact is delivered outside the repo, and the comment says in its own words that the artifact is deployed as a one-off artifact and not committed to any branch, with credentials coming from the permissions declaration. Verification at the PR, release at the push — the two workflow classes each guard their own gate, and when we design a release line for our own project later, we can lay it out against this shape.

## pdf.yml: a three-stage chain of plan, build, and publish

The 700-line pdf.yml closes things out. It typesets each volume's tutorial into a PDF; we won't go line by line, but sketch the skeleton by structure. Three jobs, named plan, build, and publish, with line numbers counted from the original file:

| job | original line | depends on | starts when |
|---|---|---|---|
| plan | 42 | none | manual trigger, or a PR gets the export-pdf label |
| build | 137 | needs: plan | no extra condition |
| publish | 304 | needs: plan and build | manual trigger, publish input checked, and book set to all |

There's something new in how the trigger is written; we quote lines 3 to 26 of the original file:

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

pull_request gains a types: [labeled]: not every PR action triggers it, only the labeled action does. Together with the if inside plan further down, the label name also has to be export-pdf for anything to actually move. For a 700-line heavy job, an ordinary PR doesn't even need a label — it just won't run. workflow_dispatch carries inputs (input parameters), three of them, book, language, and publish, with types, defaults, and choices all written out. Article 1 said there are parameters beyond the button; the parameters are declared right here, and when we trigger manually the page shows a form — just fill it in.

Here's the declaration section of the plan job, lines 42 to 55 of the original file:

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

What it does isn't complicated: work out which books to build this time. On a manual trigger it goes by inputs.book; on a PR trigger it goes by the label condition. The calculation happens in a step named Validate selection and create matrix — we won't go deep into the script, the mechanism is one sentence: results are written into the job's own outputs. outputs is the handoff spot a job leaves for downstream; the declaration lists three names, matrix, expected_books, and expected_count, and downstream jobs read them by name after attaching needs. The if on the job decides whether it starts work, and the condition reads the same way as article 1's expressions: manual trigger, or the event is a label being applied and the label name is export-pdf. If neither entry matches, plan doesn't run, and the whole chain behind it stays put.

build's declaration is only four lines; we quote lines 137 to 140 of the original file:

```yaml
  build:
    name: ${{ matrix.book }} (${{ matrix.language }})
    needs: plan
    runs-on: ubuntu-latest
```

The weight is all in the name line. <span v-pre>&#36;{{ matrix.book }}</span> and <span v-pre>&#36;{{ matrix.language }}</span> are expressions, and each build job takes the values from its own row as its name. Article 1 only mentioned the matrix by name; here we meet it properly: a static matrix is a hardcoded group of combinations in the config, say two books in two languages laid out as four rows. A dynamic matrix is only computed at runtime — plan works out how many books were selected this time, the matrix gets that many rows, and build starts work row by row, one job per book. If a book fails, the name in the tab tells you which one, since both the book name and the language are in it.

They also keep the scene when something fails; we quote lines 218 to 229 of the original file:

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

The step carries if: failure(), which in plain words reads: only run this step if a failure has already happened by the time we get here. It packages and uploads the build scene of the book that failed; name carries matrix.book and matrix.language, so the scene is filed under the book's name and doesn't mix with other books. The comment above the step explains why the scene gets uploaded: a pagination failure can't be reproduced locally on the runner, page breaks are decided by font metrics, and uploading the runner's own intermediate artifacts is what lets us compare them against a local run. Comments are maintenance notes written for maintainers — don't skip them when reading a workflow; real problems often hide in notes like these.

Here's publish's declaration section, lines 304 to 313 of the original file:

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

needs is written as a list, so it only gets its turn once both upstream jobs, plan and build, have succeeded. The if's three conditions read together as: the event is a manual trigger, inputs.publish is checked true, and inputs.book is set to all. Normally, a PR's exported PDF only becomes an artifact, and whoever wants it downloads it. To publish the latest full set as a continuously updated Release, you have to trigger manually, check publish, and pick all. The three conditions block the same thing: don't ship a half set, or a build whose origin doesn't match. plan also does a pre-check on the publish parameters; if publish is checked, the book must be all, the language must be Chinese, and the trigger must be on the default branch — otherwise it errors out and stops, and the whole chain never starts. publish has its own check inside too, in a step named Refuse a stale default-branch build: before publishing it verifies the source commit is the current head of the default branch, and if it doesn't match, it doesn't publish. Upstream conditions plus the origin check — by our count, the publish action is fenced by several layers front and back.

concurrency appears in pdf.yml as well, written more elaborately than deploy.yml's; we quote lines 34 to 39 of the original file:

```yaml
# Publishing runs share one queue from the beginning, so an older, slower run
# can never move the rolling tag backwards after a newer run. Labeled PR
# previews use one replaceable run per PR; manual previews remain independent.
concurrency:
  group: pdf-books-${{ github.repository }}-${{ github.event_name == 'pull_request' && github.event.label.name == 'export-pdf' && format('pr-{0}', github.event.pull_request.number) || github.event_name == 'workflow_dispatch' && inputs.publish && 'publish' || format('run-{0}', github.run_id) }}
  cancel-in-progress: ${{ github.event_name == 'pull_request' }}
```

deploy's queue is a simple group: pages; pdf.yml's queue name is an expression assembled at runtime, and we read it as three cases. Publishing runs are all filed under publish and share one queue, and the comment gives the reason for ordering them that way. The reason an older, slower run can't move the rolling Release backwards is exactly that they're in the same queue, executing one at a time in arrival order, and nobody can cut in and displace a newer publish. PR-exported previews queue separately by PR number and don't interfere. Manual previews without the publish parameter land each time on an independent run-{run_id} queue name, mutually unrelated. cancel-in-progress takes its value by event: PR exports may be displaced by a newer run, publish runs are not cancelled. Set against deploy's queue, it's the same field with the tightness of the constraint following the risk of the action: a preview being displaced is no big deal, a publish being displaced is a problem.

You could recognize the skeleton with your eyes closed — name, on, jobs, all three intact, the same three-section form as hello.yml. What a complex workflow adds is a few adjustable pieces of config: conditions go to if, order goes to needs, spreading out goes to matrix, and upstream hands results to downstream through outputs. However much config there is, the reading method doesn't change: follow the indentation to see what belongs to what, order things by needs, and which job runs under which conditions is written in if.

## Looking at all six files together

With the three deep reads done, all six are in front of us. The mapping between responsibility and trigger folds into one table, with line counts taken from the original files:

| file | lines | trigger | what it does |
|---|---|---|---|
| lint.yml | 46 | PR targeting main | markdownlint plus frontmatter validation |
| content-quality.yml | 33 | PR with paths filter | doc quality checks |
| build-check.yml | 54 | PR targeting main | site build verification |
| build-examples.yml | 246 | manual, plus PR and push, both with paths | four-line C++ example compile |
| deploy.yml | 82 | push to main plus manual | site publish to GitHub Pages |
| pdf.yml | 700 | PR labeled export-pdf plus manual with parameters | typeset tutorials into a PDF |

There's a pattern to see in the table: what trigger a file hangs on follows how heavy its work is. The three light checks — lint, content-quality, build-check — all hang on PRs, so the check runs before the change merges, and a failing check keeps the PR hanging. build-examples is a heavy check: it hangs on PRs but narrows the range with paths, so machine time is spent only on the changes that should run it. deploy hangs on a push to main, and the publish action recognizes only the mainline. pdf is the heaviest — an ordinary PR can't even stir it; it takes an export-pdf label or a manual trigger with parameters. The six don't interfere with each other, each triggering off its own on, and when you open a PR, the checks that show up are the ones whose trigger conditions match.

When you set up CI for your own project you can borrow this division of labor directly: light checks hang on PRs as a matter of course, heavy builds filter by paths, release narrows to the mainline, and the heaviest work hangs on manual triggers with parameters. Don't worry about having many files; at review time you look at whichever file covers the class of task being changed, and the diff stays clean.

## What's left in this chapter

Chapter 6 has four articles, and we've read the first two. The actions we saw in deploy.yml and publish get a fuller context in the "Version Management and Release" article, which covers how commits get versioned and how build artifacts get shipped. "The Doc Site Quality Loop" covers how the doc site's own quality checks turn. Both articles are already written; you can get to them from the [chapter index][ch06-index].

## On reproducibility

This article's factual standard is the same as article 1's, stated plainly: all the YAML pasted into the body comes from the original files in the repo's .github/workflows/, word-for-word, and anything quoted as a whole section has line numbers so you can check it against the original. Nothing was tested at the run layer: our writing environment can't reach GitHub's runners, so the four build lines' actual compilation, the Pages deployment, and the PDF publish flow were never run, and the body doesn't treat run results as facts. Numbers like the 147 projects are quoted from the original files' comments and weren't tested separately; line counts follow the original files.

## Accompanying example

This article's case study is the repo's own .github/workflows/, and all six files appear in the body: from build-examples.yml we quoted the trigger section and the whole host line; from deploy.yml the opening section, the build job, and the deploy job; from pdf.yml the trigger section and the three jobs' declaration sections, the failure diagnostics section, and the concurrency section; and lint.yml, build-check.yml, and content-quality.yml had their full text or trigger sections quoted in article 1. To design CI for your own project along these lines, divide tasks into files by responsibility, start with the lightest one, and lay down the second once the first runs smoothly. The practice template hello.yml lives in code/examples/vol7/ci/minimal/; article 1 used it to get started, and this article doesn't need it.

## References

- [GitHub Actions official docs][actions-docs], the main entry point for fields like permissions, concurrency, and needs.
- [Workflow syntax reference][actions-syntax], the entries for jobs' if, needs, strategy.matrix, and outputs are all on this page.
- [Events that trigger workflows][actions-events], pull_request's types filter and workflow_dispatch's inputs syntax.
- [Using secrets in Actions][actions-secrets], storing and referencing credentials; this article's OIDC declaration is a close relative.
- [Running jobs with different versions in a matrix][matrix-docs], the official entries for static and dynamic matrices.
- [Dependency caching][cache-docs], the formal explanation of actions/cache's key and restore-keys.

[basics]: 01-github-actions-basics.md
[ch06-index]: index.md
[actions-docs]: https://docs.github.com/en/actions
[actions-syntax]: https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-syntax
[actions-events]: https://docs.github.com/en/actions/reference/workflows-and-actions/events-that-trigger-workflows
[actions-secrets]: https://docs.github.com/en/actions/how-tos/write-workflows/choose-what-workflows-do/use-secrets
[matrix-docs]: https://docs.github.com/en/actions/how-tos/write-workflows/choose-what-workflows-do/run-job-variations
[cache-docs]: https://docs.github.com/en/actions/reference/workflows-and-actions/dependency-caching
