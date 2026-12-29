---
title: "GitHub Actions basics"
description: "The three checks from chapter 5 all rely on running by hand: GitHub Actions ties them to push and PR events so they run automatically. The workflow file goes in the .github/workflows/ directory, on sets the trigger, jobs and steps organize the work, uses references a ready-made action, run executes a shell command — six real workflows plus one minimal example as the teaching material"
chapter: 7
order: 1
tags:
  - host
  - cpp-modern
  - intermediate
  - 实战
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 20
prerequisites:
  - "vol7 ch05 01: Static analysis"
  - "vol7 ch05 02: Sanitizer"
  - "vol7 ch05 03: Formatting and automation"
related:
  - "Static analysis"
  - "Sanitizer"
  - "Formatting and automation"
translation:
  source: documents/vol7-engineering/chapter06-ci-release/01-github-actions-basics.md
  source_hash: f5b7f79ab5faa72234e69e8548b255878ac943085bc600e9ff5f6bd3ee8b4590
  translated_at: 2026-12-03T16:21:22+00:00
  engine: deepseek-flash
  token_count: 8347
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# GitHub Actions basics

The previous article, [Formatting and Automation][prev], walked the local chain through to the end: the config fixed the layout, dry-run produced an exit code, the hook used that exit code to block the commit. The gap was right there in front of us too. The hook lives in `.git/hooks/`, `.git` doesn't go into version control, a clone doesn't bring it along, so everyone has to install it themselves — and whoever doesn't install it has their commits slip right past the checks. The layer everyone has to pass through, that direction points at CI.

This article fills in that CI gap. The tool we use is GitHub Actions, a service built into GitHub, so you don't have to stand up a server of your own: put a YAML file in the repo, write down which event triggers it and which commands to run, push it up, and it takes effect. From then on, the moment a commit is pushed or a PR (Pull Request) is opened, the checks run automatically, and you don't have to rely on memory anymore.

Continuous integration (CI) is the name of this kind of practice. Let's unpack it in one sentence: a team merges code into the trunk frequently, and every merge builds and verifies automatically, so problems surface the same day instead of piling up until the night before release. GitHub Actions makes that a built-in service. The config lives in the same repo as the code, and one YAML file under `.github/workflows/` manages one pipeline.

We don't translate the word workflow, following the community's habit: it means an automated process file placed in `.github/workflows/`, written in YAML. Wherever this article says workflow or pipeline, that's what it means.

The CD in the chapter name means continuous delivery and continuous deployment: beyond building and verifying, you publish the built artifacts. CI and CD are often written together, and `deploy.yml` in the repo is the CD half of the job — push to main and it builds and publishes. By the time you read it, you'll have the background.

The teaching material is the repo's own, so let's lay out what we've got. `frontmatter` is the metadata wrapped between the two lines of three dashes at the top of every Markdown article, and you'll meet a step that checks it in a moment. Under `.github/workflows/` sit six workflows that are really in use, the shortest 33 lines and the longest 700. Documentation lint, frontmatter validation, documentation quality checks, the site build, C++ example compilation, site deployment, PDF typesetting — all of it runs in there. The minimal example for teaching is called hello.yml, 20 lines, under `code/examples/vol7/ci/minimal/`, and it's what we start from when writing a workflow from zero.

By the end of this article you can read the configs of all six workflows in the repo, write your first workflow, and know where to look up the syntax. Advanced topics like matrix builds (one config spreading out over combinations of environments), self-hosted runners (using your own machine as the runner), and billing and limits are not covered here.

## Checks can't rely on memory

The three checks assembled across the three articles of chapter 5: [Static Analysis][analysis] checks the writing layer for dangling references, missing `override`, and copies nobody needed, [Sanitizer][sanitizer] checks for out-of-bounds access and overflow at runtime, [Formatting and Automation][prev] checks whether the formatting is consistent. Every command is typed by you, and whether and when you run them depends on memory.

Memory isn't reliable, and we saw the remedy back in the formatting article: a git hook remembers for you and checks before the commit lands. The hook's limits were laid out in that same article too — it's voluntary insurance, it can govern you but not others, and the need for everyone to pass through it can't be met at the local layer.

CI fills exactly that gap: it ties the checks to code events. We push a commit to the remote, or open a PR, GitHub receives the event, automatically runs the checks written in the repo, and the results hang on the PR where everyone in the repo can see them. Checks go from "someone remembers to run them" to "the event arrives and they run", and memory drops out of the process as a variable.

Results hanging on the PR is worth more than "they ran". When you review, you open the PR and see the status of each round of checks, without asking in chat "did this run". For a failing one, the author gets the scene from that same record: which step failed, where the log stopped, all of it. The tests from chapter 4 are regulars in CI too, and we can write them in as a step just the same.

Running locally and running in CI each have their use. Local runs give the fastest feedback, an answer a few seconds after the command. CI runs are the backstop for everyone: whoever forgets to run locally still gets checked on the PR. Only when both loops spin is the checking complete, and after this article you'll have both.

How many events are there — counting what the repo's six use, three. push, a commit pushed to a branch. pull_request, a PR opened or updated. workflow_dispatch, a person clicking a button on the page to trigger it by hand. Other triggers (scheduled jobs, Release publications) are all in the official docs, and this article follows what the repo has actually used.

Let's give GitHub Actions its identity in two sentences. It's GitHub's own service, and the config lives in the same repo as the code: the workflow file goes into the `.github/workflows/` directory in YAML, push it up and it's live, with no registering or configuring on another platform. When it runs, GitHub carves out an Ubuntu VM, checks the repo out, executes the steps written in the file, and when it's done records the result against the corresponding commit or PR.

The carriers are clear too. The six real workflows are this article's live textbook, and every example is taken from them. hello.yml is the minimal teaching version. Six plus that one — below we start from the most representative one and spread out to the rest.

## The three-section skeleton of a workflow

Let's start with the real workflow that's easiest to get into. lint.yml, 46 lines, handles markdownlint for the docs and frontmatter validation, triggered when a PR targets main. The whole thing is pasted below, word for word with the file in the repo, so you can keep the original open alongside it:

```yaml
# Documentation Lint Workflow
# Runs markdown linting and frontmatter validation on PRs

name: Lint Documentation

on:
  pull_request:
    branches: [main]

jobs:
  markdown-lint:
    name: Markdown Lint
    runs-on: ubuntu-latest

    steps:
      - name: Checkout repository
        uses: actions/checkout@v4

      - name: Run markdownlint
        uses: DavidAnson/markdownlint-cli2-action@v17
        with:
          config: 'documents/.markdownlint.json'
          globs: |
            documents/**/*.md
            !documents/**/index.md

  validate-frontmatter:
    name: Validate Frontmatter
    runs-on: ubuntu-latest

    steps:
      - name: Checkout repository
        uses: actions/checkout@v4

      - name: Set up Python
        uses: actions/setup-python@v5
        with:
          python-version: '3.11'

      - name: Install dependencies
        run: |
          pip install pyyaml

      - name: Validate frontmatter
        run: |
          python scripts/validate_frontmatter.py
```

The skeleton is three sections from top to bottom, and we'll read them one at a time. The first section, `name: Lint Documentation`, names the workflow, and that's what shows in the list on the Actions tab. The two `#` comment lines under the name are written for people, the machine doesn't read them.

The second section, `on:`, owns the trigger conditions. What's written here is the pull_request event, and `branches: [main]` is the filter, read as: it only triggers when the PR's target branch is main. Open a PR pointing at main and it runs, a PR pointing at another branch and it doesn't. branches filters the target branch and doesn't care what the source branch is called — this one is easy to read backwards, so watch it.

Let's read the hierarchy of `on:`: one indent under on is the event name, pull_request. One more indent under the event name is the filter item, branches. YAML's indentation is the dependency relationship, and branches is a child of pull_request, not written under anything else. When you read someone else's workflow, follow the indentation to see what belongs to what, and going section by section won't get confusing.

The third section, `jobs:`, owns the work, and we'll identify the two jobs. One is called markdown-lint, the other validate-frontmatter. A job is an independent unit of work: GitHub gives each job a clean machine, and it starts by checking out the code. The two jobs run in parallel by default and don't wait for each other.

Each job carries a `name`, the display name written in the YAML: one is Markdown Lint, the other Validate Frontmatter. Let's lay out the division between id and name: the id is written in the config and referenced from elsewhere, the name is for people. A job without a name is legal too, and the display falls back to the id — that's how hello.yml writes it.

`runs-on: ubuntu-latest` is written on the job and picks the machine. ubuntu-latest is an Ubuntu VM that GitHub provides, officially called a runner: name it and the machine is there, and you don't have to prepare hardware or an OS. The two jobs each get a machine and run their own steps, and one failing doesn't drag the other down.

Under the job is `steps`, executed one after another. Steps come in two shapes, and lint.yml happens to have both, so let's look at one of each: `uses` references a ready-made action, `run` executes a command directly in the machine's shell.

Let's walk the markdown-lint job, two steps. The first step `uses: actions/checkout@v4` checks out the repo code — the machine is empty when the workflow starts, so the code has to be fetched. The second step `uses: DavidAnson/markdownlint-cli2-action@v17` runs markdownlint, and the parameters handed to the action come after `with:`: config points at `documents/.markdownlint.json`, globs writes the range of files to check. The value of globs carries a pipe, and in YAML a pipe means multi-line text: the indented lines are joined as-is into one value, so markdown files anywhere under documents count, and index.md is excluded.

Let's count the validate-frontmatter job: four steps. checkout fetches the code, `actions/setup-python@v5` installs Python 3.11, the two shell lines under `run:` install pyyaml and then run `python scripts/validate_frontmatter.py`. That script is the repo's own frontmatter validation, the very check that runs on PRs when you contribute to this repo, moved to the cloud as-is.

Let's lay out the division between the two step shapes once more. `uses` references an action someone else wrote — common jobs like checking out code and installing a language runtime are made into actions by GitHub and the community, and you reference them by name. `run` is writing the command yourself: the repo's own scripts, its own build commands, anything the shell can run. `@v4` and `@v17` are version numbers that pin the reference to a version, so when upstream upgrades, if you don't follow, the behavior doesn't change.

The number of steps has no cap, add or remove as needed. The markdown-lint job in lint.yml walks two steps, build-check.yml goes to nine. One task, one step is the handiest granularity: the name matches the task, and when it fails you can tell from the step name which one broke.

Up to lint.yml we've only seen one trigger, and the other files fill in the remaining two kinds. Here are the trigger conditions of the six, with line counts taken from the original files — use it as a map of the six:

- build-check.yml (Build Check): pull_request targeting main, 54 lines.
- build-examples.yml (Build Examples): workflow_dispatch manual, plus pull_request and push, both with paths filters, 246 lines.
- content-quality.yml (Content Quality): pull_request with a paths filter, 33 lines.
- deploy.yml (Deploy VitePress): push to main, plus workflow_dispatch, 82 lines.
- lint.yml (Lint Documentation): pull_request targeting main, 46 lines.
- pdf.yml (Build PDF books): pull_request targeting main with a labeled filter (only triggers once the PR gets a label), plus workflow_dispatch, 700 lines.

The six add up to 1161 lines. Looks like a lot, but you've already seen the skeleton, and the rest is the same structure filled with different content. Come back to it after finishing this article and there's no part of those 1161 lines you can't read.

Several files coexist under `.github/workflows/`, they don't interfere, and each triggers by its own `on`. Open a PR and the lint and build-check checks hang on it at the same time — that's the coexistence at work. Many files don't mean they all run at once: which ones run is decided by the event and the filters.

Let's look at how the push trigger is written in deploy.yml, `on:` pulled out:

```yaml
on:
  push:
    branches:
      - main
  workflow_dispatch:
```

`push.branches` is written list-style as `- main`, so merging a commit into main triggers it, and the site's build and publish follow the code. workflow_dispatch sits alongside so you can also re-run by hand without pushing code: the action happens on the repo page's Actions tab, a workflow with workflow_dispatch has a run button next to it, pick it and click and it runs.

workflow_dispatch also supports letting the manual trigger take parameters, such as which target to run. How to write them is a matter for the official syntax page, and where the repo files use it, this article doesn't expand — just know that besides the button there are parameters.

The paths filter is another layer of selection. Let's look at content-quality.yml, `on:` pulled out:

```yaml
on:
  pull_request:
    paths:
      - 'documents/**/*.md'
      - 'scripts/check_quality.py'
      - 'scripts/tags.py'
      - 'scripts/tags.json'
      - '.github/workflows/content-quality.yml'
```

paths lists a group of path patterns, and if a change doesn't land on one of them, the workflow doesn't trigger. The documentation quality check only cares about markdown under documents, its own check scripts and tag data, plus the workflow file itself. Change a page of docs and it runs. Change C++ example code and it doesn't move a character — build-examples.yml takes over. Each handles its own range, no machine spins idle.

What's written in paths is a glob pattern. Let's read the notation: `documents/**/*.md` points at markdown files at any depth under documents, and a leading exclamation mark negates, removing the matched files from the range. The official syntax page has complete entries for how patterns combine, and the common cases are covered by copying how the repo's files are written.

A single workflow's `on` can hold several events at once. build-examples.yml writes workflow_dispatch, pull_request, and push into the same on, so whichever comes triggers it, and paths follows each event. How finely to write the triggers is a real decision at config time: run on any change anywhere in the repo and the checks are the most complete, and machine time is spent the most. Narrow the paths and you only spend time on changes that should be checked. The six files each open and close by their range of concern, and weigh it the same way when writing your own.

Writing it and having it not run is common. Let's troubleshoot in order: is the directory right, `.github/workflows/` not off by a single character. Are the `on` conditions right, is the push branch and the PR target branch the same as written. Is the suffix recognized — GitHub doesn't read extensions other than `.yml` and `.yaml` as workflows. If all three are right and it still doesn't run, push an empty commit to try to trigger it, and if it still doesn't move, go over the YAML indentation layer by layer.

::: warning A wrong directory means it doesn't take effect
GitHub only recognizes the `.github/workflows/` directory. Put the file in the repo root, or in `github/workflows/` missing a dot, and there's no error — the workflow just doesn't take effect. Check the full path before pushing, go over the spelling of the directory name and the file name, and it's only in place once you can see it on the Actions tab after pushing.
:::

::: tip Use spaces for indentation
YAML expresses hierarchy through indentation, and indentation must use spaces, not Tab. After pasting an example, run your eyes over the indentation: two spaces or four doesn't matter, aligning at the same level does. Get one line of indentation wrong and the whole file can't be read, and the workflow just sits there not running.
:::

## A minimal example: writing one from scratch

The skeleton is understood, now let's write one from scratch. The example hello.yml is under `code/examples/vol7/ci/minimal/`, 20 lines, with each of the three skeleton sections in place. The whole thing is pasted below, word for word with the example:

```yaml
name: Hello CI

on:
  push:
    branches: [main]
  pull_request:

jobs:
  greet:
    runs-on: ubuntu-latest
    steps:
      - name: Checkout
        uses: actions/checkout@v4
      - name: Say hello
        run: echo "hello from CI"
      - name: Show context
        run: |
          echo "event: ${{ github.event_name }}"
          echo "ref: ${{ github.ref }}"
          echo "commit: ${{ github.sha }}"
```

The first section, `name: Hello CI` — name it what you like, it isn't bound to the file name: name the file hello.yml and put something else in name, and it still runs. The file name isn't picky either: both the `.yml` and `.yaml` suffixes are recognized, just put it in the right directory.

Under `on:` two kinds of trigger coexist, and we'll read them one by one. `push.branches` says `[main]`, so pushing a commit to main runs it. `pull_request` carries no filter after it, so any PR triggers it, with no limit on the target branch. Reading it against lint.yml makes a neat pair: lint.yml's pull_request is limited to target main, hello.yml's isn't, and how wide to open it is up to you in the config.

Under `jobs:` there's one job named greet, also named at will. `runs-on: ubuntu-latest` picks GitHub's Ubuntu machine. Let's go through the three steps one at a time: the first step `uses: actions/checkout@v4` checks out the code. The second step `run: echo "hello from CI"`, a single-line command, executed in the shell. The third is also `run`, written multi-line, and the three indented echo lines after the pipe execute one after another.

The `${{ }}` in the third step is expression syntax: two pairs of curly braces wrapping it, reading the runtime context. Let's read the three variables. `github.event_name` is what event triggered this run — push coming in means push, a PR coming in means pull_request. `github.ref` is the name of the branch or ref, `github.sha` is the commit hash this run corresponds to. Print the three values and you see at a glance what triggered a run, on which ref, and on which commit.

`${{ }}` isn't part of the shell — GitHub substitutes the expression for a value before the step executes, so the shell receives text that's already been replaced. That's why expressions can go inside quotes, on any line of a multi-line run, and we don't have to worry about them interfering with commands like echo.

The contexts go beyond these three: the full list of groups like github, runner, secrets is on the official syntax page, and you look up whichever you use. The three hello.yml picks are the most common starter group — when you read someone else's workflow and see `${{ }}`, go match the name against the list and most will match.

One more thing about the temper of a multi-line `run`: lines execute in order, and if the previous line fails, the next doesn't run and the job fails with it. If you want every line to run before judging, that's a matter of how you write the script — what the workflow layer honors is order plus exit codes.

Use hello.yml as a template: to turn it into your own check you only change the `run` steps — swap the echo for the command you want to run, open or close the trigger branches per project, and you have a workflow that runs.

For practice, one step is worth taking: add a second job to hello.yml, split its echos across two jobs with a few lines each, and after pushing you'll see the two jobs side by side on the tab — you'll have seen with your own eyes what multiple jobs look like. Don't worry about breaking it: the check goes red, change it back and push again.

The landing point is here: put hello.yml into your project's `.github/workflows/` directory, push it to GitHub, and the next time you push to main or open a PR it runs automatically, with nothing to install on your machine. Whether it ran, which step it got to, what it printed — the full record is on the repo's Actions tab. Locally you only see the YAML, running is GitHub's side of the job.

## How to read the repo's real workflows

hello.yml runs in 20 lines, and a real workflow is still the same skeleton, the difference being more steps and a fuller environment. Let's look at build-check.yml, 54 lines, triggered by a PR targeting main, handling build verification for the whole site: if the site doesn't compile, the check on the PR is in a failing state. The whole thing pasted below, word for word with the repo:

```yaml
name: Build Check

on:
  pull_request:
    branches: [main]

jobs:
  build:
    runs-on: ubuntu-latest

    steps:
      - name: Checkout
        uses: actions/checkout@v4
        with:
          fetch-depth: 0

      - name: Setup pnpm
        uses: pnpm/action-setup@v4

      - name: Setup Node.js
        uses: actions/setup-node@v4
        with:
          node-version: '22'
          cache: pnpm

      - name: Setup Python
        uses: actions/setup-python@v5
        with:
          python-version: '3.12'

      - name: Create Python virtual environment
        run: python -m venv .venv

      - name: Install dependencies
        run: pnpm install --frozen-lockfile

      - name: Test build cache
        run: pnpm test:build-cache

      - name: Restore build cache
        uses: actions/cache@v4
        with:
          path: site/.vitepress/.build-cache
          # 按提交归档,历史变化但文件内容相同时也能保存新的 manifest。
          # build.ts 再按逐卷指纹判定复用;与 deploy.yml 使用相同规则。
          key: vitepress-build-v2-${{ runner.os }}-${{ github.sha }}
          restore-keys: |
            vitepress-build-v2-${{ runner.os }}-

      - name: Build
        run: pnpm build
        env:
          NODE_OPTIONS: --max-old-space-size=6144
          BUILD_CONCURRENCY: 8
```

The skeleton is exactly like hello.yml: name, on, jobs, with runs-on plus steps under job. Steps go from three to nine, let's count from the top: checkout pulls the code, pnpm (the package manager of the Node ecosystem, which the site project uses to install dependencies), Node, and Python get installed one at a time, create the Python virtual environment, install dependencies, test the build cache, restore the cache, and finish with `pnpm build` to build the site. Read end to end, it's an empty machine being configured step by step into one that can build this site.

The build-check.yml job has no `name`, its name in the config is build, and the display falls back to the job name — you've already seen what it looks like when both jobs in lint.yml write a name. The division between name and id gets half demonstrated in each of the two files.

Every step has a `name`, a label for people, written one by one in the config. Among the nine steps, `uses` references five things: actions/checkout, pnpm/action-setup, actions/setup-node, actions/setup-python, actions/cache, each an independent repo on GitHub with the README and parameter table right there, and every parameter written after `with:` has an entry you can find there. checkout is almost always the first step of every job — with the code not on the machine, not a single later step can move.

`fetch-depth: 0` is a checkout parameter whose meaning this article doesn't expand on, and here we set one general rule for reading real workflows: don't memorize parameters, look them up on the action's docs page, every parameter has a corresponding entry. For the five actions in the `uses` list, their docs are their own repos, and you find them by following the name.

Let's read the division among the three environment steps too. setup-node and setup-python each install their own runtime, with the version passed in through `with:`, Node 22 and Python 3.12. The venv step is the `run` shape, `python -m venv .venv` runs as-is in CI, and what it produces is a virtual environment with the same structure as the local project's — the `.venv` you build locally with the same command installs into that structure it creates.

One of setup-node's parameters is `cache: pnpm`, and the action that installs the runtime handles the dependency cache on the side. An action's capabilities are all written in its own README parameter table, so glance at that table when you go looking for an action — it often turns up something that saves you several steps.

The cache step reads a bit differently, let's go slowly. `build.ts` in the quoted comment is the repo's script for building the site. actions/cache manages the cache, key is the key for storing and retrieving this time, restore-keys is the prefix-matching fallback: a hit reuses the previous cache, and a miss doesn't hold up the build. How to name the cache and when to store and retrieve it is a matter for its docs, and this article only honors the position: restore goes before the build, the build goes at the end, and the order has to be right for the cache to mean anything.

restore-keys's value carries a pipe too, the same multi-line text notation as globs in lint.yml. Recognize this YAML syntax once and other files won't be strange anymore — what we accumulate reading the six files is this kind of portable recognition.

The Build at the end is the `run` shape, and `env:` passes environment variables to the step, two items, NODE_OPTIONS and BUILD_CONCURRENCY, which the build command can read when it runs. Environment variables written on a step only affect that step, and notation-wise it's level with `run:`, both indented under the step name — compare the YAML and you'll see it.

Look back at the two jobs in lint.yml: the multiple-jobs story is complete by this section. One workflow can have several jobs, each running independently — markdown-lint doesn't wait for frontmatter validation and vice versa, and each records its own result. build-examples.yml goes further: four jobs, four build lines. Let's count: one Ubuntu line for host, two Windows lines with MSVC and mingw, one STM32 cross-compile line — four lines start together on one trigger.

Let's report the four job names too: build-host, build-host-msvc, build-host-mingw, build-stm32, visible as soon as you open the file. Whichever line fails, the failure is recorded under that line's name, they don't mix. Cross-platform projects guard by separate lines in CI, and multiple jobs are how that's done.

runs-on has shown two answers by now, let's put them side by side: ubuntu-latest handles Linux, windows-latest handles Windows, and the `runs-on` of the two Windows lines says windows-latest. GitHub's machines are chosen by label, other system labels are listed in the docs, and what the repo's six use is ubuntu-latest and windows-latest.

There's a principle to see in the trigger distribution of the six: verification ones hang on PRs, blocking before the code goes in. Release ones hang on push to main, publishing only after the code reaches the trunk. The manual button is given to both, for re-runs. When configuring your own workflows, pick triggers by responsibility — the same idea as the six's distribution.

The remaining two aren't expanded on in content, but let's report their existence and purpose: deploy.yml, 82 lines, pushes to main to build and publish the site, going through GitHub Pages. pdf.yml, 700 lines, the longest of the six, typesets each volume's tutorial into PDF. The trigger conditions of both are in the map above — go through them yourself with this article's reading method, and find the corresponding paragraph in the body for anything you can't read.

Reading a real workflow is just the order we walked through here: see when it runs from `on`, see how many things it splits into from `jobs`, for each job look at `runs-on` and `steps`, steps split into `uses` and `run`, parameters follow `with:` and `env:`, and look up anything uncertain in the action's docs. An open-source project's CI is mostly a few files like this, and going through them with this routine, there's nothing structurally unreadable. Once you've been through the repo's six, look at any GitHub open-source project's CI config — there's nothing new in the skeleton.

Let's add one link to the hardening thread. The compile profile is fixed in CMakePresets.json, covered in [that article in chapter 1][presets]. The check set is fixed in `.clang-tidy` and the formatting in `.clang-format`, both chapter 5 matters. CI's workflow is fixed in `.github/workflows/`, which is this article. Config follows the repo rather than a person's memory, and with CI the whole chain is pulled together: everyone runs the same file.

## secrets and sensitive information

deploy.yml among the six handles publishing: push to main triggers it, and it sends the built site to GitHub Pages. Publishing actions like this touch resources outside the repo, and need credentials to back them. How deploy.yml hooks it up specifically isn't expanded here — the file is at `.github/workflows/deploy.yml`, read it whenever you like.

What needs explaining is where credentials live, so let's lay out the reasoning. Sensitive information like tokens and keys isn't written into YAML: YAML goes into version control, everyone can see it, and once it's in the history it can't be cleanly deleted, so writing it in means publishing it. GitHub's storage place is Secrets in the repo settings (under Settings, Secrets and variables, the Actions group). Once stored, a workflow references them with <code v-pre>&#36;{{ secrets.名字 }}</code>, and at runtime GitHub hands the value to the step, while the YAML source file always holds only the name, never the value.

<code v-pre>&#36;{{ secrets.名字 }}</code> is the same expression syntax as <code v-pre>&#36;{{ github.sha }}</code> in hello.yml, both read contexts, and the secrets group reads values already stored in settings. The principle lines up: what can be public goes in the YAML, what can't goes in Secrets, and the workflow only writes the name. Any workflow you write later that deploys, publishes a Release, or pushes somewhere else takes its credentials from Secrets.

Secrets' use isn't limited to publishing — a third-party service's token, a packaging signing key, any value you don't want in version control goes through Secrets, and the reference notation is the same.

One more thing about naming: uppercase with underscores is the common habit, matching how environment variables are named. A misspelled name at reference time doesn't error, what you get at runtime is an empty value, so when a program does strange things from missing config, go back and check the name's spelling.

## Moving the checks to the cloud

Back to the gap chapter 5 left. The parts for the three checks in workflow form are all assembled by now: write pull_request as the trigger, write run as the step, and the commands are those you've run locally. A non-zero exit code makes the step fail, the job fails with it, and the check on the PR is in a failing state. The formatting article turned "not formatted" into exit code 1, and that local mechanism works as-is in CI.

clang-tidy's stance was laid out in [Static Analysis][analysis]: it reports warnings, and the build carries on. To stop it in CI, you have to make it end with a non-zero exit code — the switch that upgrades warnings belongs to its own docs, and we verify locally before configuring it into a workflow, confirming it stops the build and doesn't misfire. Sanitizer works the same way: turn the compile switch on, and in the step that runs the tests errors show up, the exit code is non-zero, and the check fails.

The full method for wiring Sanitizer and coverage into CI belongs to later articles, updated per plan, so let's just keep the direction in mind — the [chapter index][ch06-index] lists this chapter's articles.

The hands-on path follows hello.yml: create `.github/workflows/` in your project, put a workflow of your own in it, push it, and watch it spin on the Actions tab. Once it runs smoothly, add steps one at a time and move the three chapter-5 checks in one by one. CI config follows the repo and changing it goes through review, and one wrong config hangs everyone's commits together, so we go in small steps, with each change accepted by a real run.

You may have been through this yourself: you submit an article to this tutorial, and what runs automatically on the PR is this set of checks — markdownlint, frontmatter validation, documentation quality check, and if the change touches C++ examples, the example builds across four lines as well. The repo's six files aren't just teaching material, they're the gate every article actually passes.

## On reproducibility of the output

This article's factual footing differs from the earlier ones, so let's be clear: all the YAML pasted in the body comes from the repo's real files under `.github/workflows/` and `code/examples/vol7/ci/minimal/hello.yml`, word for word, and the line counts and trigger conditions are counted and pulled from the originals too. No run output is pasted, because our writing environment can't reach GitHub's runners: the jobs' actual runs (what they print, what the tab shows) weren't measured, and the body doesn't treat run results as fact.

One more thing about the line counts and the list: numbers like 46 lines and 54 lines come from the repo's original files, and you can match them by opening them in an editor. The trigger-condition map is a paraphrase, the original only pulled the `on` sections of deploy.yml and content-quality.yml, lint.yml was pasted in full, and for the rest, compare against the original files.

The syntax-layer claims — directory conventions, trigger filters, the division between `uses` and `run`, references in expressions and secrets — come from the public parts of the GitHub Actions official docs, with sources collected in the references at the end. When you follow hello.yml and do it yourself, take the actual run on your repo's Actions tab as the behavior.

## The accompanying example

The example is under `code/examples/vol7/ci/minimal/`, two files: hello.yml is the minimal workflow pasted in full in the body, and README.md explains its triggers and usage. If you want to get your hands on it, copy it into your own project's `.github/workflows/` to start, and change the `run` steps to your own commands.

Two exercises are left, both in your own project, without touching this repo's files: replace hello.yml's echo step with a real check command and get it running. Add a branches filter to `on`'s pull_request limiting the target branch, and open a PR before and after to compare how the trigger behavior changes.

The real textbook is the repo's own `.github/workflows/`, all six are there: lint.yml and build-check.yml were pasted in full, content-quality.yml and deploy.yml had their trigger sections pulled, build-examples.yml and pdf.yml had their existence and purpose reported. Go through the remaining four with this article's reading method, and it makes a fine exercise.

## References

- [GitHub Actions official docs][actions-docs]: the workflow directory convention, trigger events, and the organization of jobs and steps come from here.
- [Workflow syntax reference][actions-syntax]: entries for every field — name, on, jobs, runs-on, uses, run — are on this page.
- [List of trigger events][actions-events]: how to write the conditions for push, pull_request, workflow_dispatch, and the rest.
- [Using secrets in Actions][actions-secrets]: where Secrets are stored and the reference notation for <code v-pre>&#36;{{ secrets.名字 }}</code>.

[prev]: ../chapter05-code-quality/03-format-and-automation.md
[analysis]: ../chapter05-code-quality/01-static-analysis.md
[sanitizer]: ../chapter05-code-quality/02-sanitizer.md
[presets]: ../chapter01-cmake-fundamentals/04-cmake-presets.md
[ch06-index]: index.md
[actions-docs]: https://docs.github.com/en/actions
[actions-syntax]: https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-syntax
[actions-events]: https://docs.github.com/en/actions/reference/workflows-and-actions/events-that-trigger-workflows
[actions-secrets]: https://docs.github.com/en/actions/how-tos/write-workflows/choose-what-workflows-do/use-secrets
