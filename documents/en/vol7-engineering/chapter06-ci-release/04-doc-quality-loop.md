---
title: "The documentation site quality loop"
description: "Open a contribution PR and the checks hang themselves on: lint.yml checks typesetting and frontmatter, content-quality.yml runs seven checkers for links, code references, tags and images, build-examples.yml's paths filter doesn't wake it for docs-only changes, only after every check passes does it merge, and once merged into main deploy.yml publishes automatically — one draft's quality loop, walked end to end in this article"
chapter: 7
order: 4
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
  - "vol7 ch06 03: Version Management and Releases"
  - "vol7 ch06 01: GitHub Actions basics"
  - "vol7 ch05 01: Static analysis"
related:
  - "GitHub Actions basics"
  - "Version Management and Releases"
  - "Static analysis"
translation:
  source: documents/vol7-engineering/chapter06-ci-release/04-doc-quality-loop.md
  source_hash: 5a7c6dfdef487795872da6cf32c6665169a841fc4adb9df730a4f4e175f7c251
  translated_at: '2026-12-03T16:21:31+00:00'
  engine: deepseek-flash
  token_count: 8704
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# The documentation site quality loop

You put one draft into this repo, open a PR, and without notifying anyone, several checks hang themselves onto it, with results written straight onto the PR page. Which ones wake up, what each one checks, where the problems it finds get fixed, and how the site updates after merge — this article walks the whole loop. The tools the first three articles put in your hands each take their place here: [GitHub Actions basics][basics] laid out the three-part skeleton and how triggers are written, [Using this repo's workflows as a case study][cases] read three of the heavy files closely, and [Version Management and Releases][release] covered where publishing goes after merge.

The checks on the loop are all old acquaintances. The whole YAML of markdownlint and frontmatter validation got pasted in article 1, and the four example build lines got read closely in article 2. What this article adds is how they are arranged in the contribution flow: who gets woken up at which moment, which layers a draft goes through from opening the PR to appearing on the site, and which layer it stops at if it fails there. We go in the order a draft travels; when we are done, look back and the loop is right there.

## A draft's journey

The journey starts the moment you push a branch and open a PR. GitHub receives the event, pulls out the on section of every workflow in the repo and compares it; the ones whose trigger matches get to work, the ones that don't go back to sleep. The mechanism was covered in article 1, and here we look at it from another angle: you are not learning syntax at this moment, you are watching what attitude six files each take toward the change in front of you.

For a contribution that only touches markdown under documents, let's put the six responses into a table, with trigger conditions taken from the original files:

| workflow | Trigger | Response to a docs-only PR |
|---|---|---|
| lint.yml | PR targeting main | Runs, does markdownlint and frontmatter validation |
| content-quality.yml | PR with a paths filter | Runs, the paths list includes markdown under documents |
| build-check.yml | PR targeting main | Runs, builds the site against your draft |
| build-examples.yml | PR with a paths filter | Stays put, the paths list is all on the code side |
| pdf.yml | Only triggers when a PR is labeled export-pdf | Stays put, an ordinary PR has no label |
| deploy.yml | Push to main | Stays put, it takes over only after merge |

Three of them get to work. lint.yml and build-check.yml carry no paths filter; on only names the target branch, so any PR targeting main runs them, no matter whether you changed docs or code. The reason they don't pick their work is size: the two together are 100 lines, all of it lightweight work, and together they hold the floor for any PR. content-quality.yml is just as light but does write paths; the reasoning gets unpacked in the next layer, and for now just note the phenomenon: its check scope hugs docs and doc data, the list is narrow, and changes that have nothing to do with it don't wake it.

For a contribution whose changes land in code/, let's read the table backwards: build-examples.yml starts its four build lines, content-quality.yml keeps sleeping, and lint.yml and build-check.yml get to work as usual. The opening and closing of paths was covered in article 2; what we add here is how to read the whole table: checks follow the change, doc matters wake doc checks, code matters wake code compilation, and they don't cover each other's shifts.

For a contribution that changes both docs and code, the checks on both sides wake together: the doc side runs per the table, and the four build lines start too. When we contribute we keep changes inside documents; checks run fast, the diff the reviewer sees is clean, and if docs and code get stirred into one PR, comments from both sides tangle easily.

And a change pushed straight to main without a PR? None of the three checks that run in the table get woken; they only answer to the pull_request event, so content pushed directly bypasses checks and goes straight into the release line. The repo's daily habit is to go through PRs; we point that fact out, and you can weigh it yourself when designing your own project's flow.

When the checks that do run finish, the results hang on the PR page, one status per check, a pass is a tick, a failure is a cross. Click the cross to see the log, which step it stopped at and what it reported — article 1 took you through that page. Ticks and crosses settled, the draft is the reviewer's turn to read closely. A cross hanging means the reviewer probably asks you to go back and fix it, and the log says what to fix and how. The round trips of fix-then-rerun are unlimited: push ten rounds and the checks follow ten rounds, each round recorded separately, the history all left on the page.

Checks and review divide the labor clearly on this page: mechanical right-and-wrong belongs to the checks, and ticks and crosses finish the first pass of screening for the reviewer. Whether the wording is any good, whether the example fits the point, belongs to people, so the review comments you get are mostly about content — trailing spaces, broken links and that kind of noise get digested by the checks before a person even speaks.

Ticks and crosses settled and the reviewer nods, the PR merges into main. For deploy.yml, a merge is a push event, and we watch the release line wake up: build the site, send the output to GitHub Pages; the chain details got read closely in [Version Management and Releases][release]. Site content turns over with the merge, and a draft's journey ends here.

The loop in this article's title — let's cash the name into a process: the step where a submission enters the circle is opening the PR, what does the gatekeeping inside the circle are the doc checks and the site build, the step where it leaves the circle is the merge, and what closes it out is automatic publishing. Every position on the circle got its own article in the previous three, and this one strings them together in the order a submission travels. The next layer looks at the three layers of doc checks: what each one checks, and why they are split apart.

## Three layers of doc checks

Of the three checks that run, two cover docs as whole layers: markdownlint handles typesetting, validate_frontmatter.py handles metadata. check_quality.py is the third layer, handling the relations between content — links, references, images, tags all fall to it. The three layers have different focuses, so we take them one at a time, and note one overlap at the end.

The tools and objects of the three layers, side by side in one look:

| Layer | Tool | What it checks | Where it runs |
|---|---|---|---|
| Typesetting | markdownlint | markdown writing conventions | CI's lint.yml, local pre-commit |
| Metadata | validate_frontmatter.py | frontmatter fields and tags | CI's lint.yml, local pre-commit |
| Content relations | check_quality.py | links, code references, images, tags, reading time | CI's content-quality.yml, manual locally |

### markdownlint: the typesetting layer

The first job in lint.yml is called markdown-lint; the whole YAML got pasted in article 1, so we won't repaste it here, only recognize what it checks. The tool is markdownlint-cli2's official action, the config points to `documents/.markdownlint.json`, and the globs pull in every markdown file under documents, with index.md excluded. What it checks are the conventions of markdown writing itself: whether heading levels skip, whether list indentation lines up, whether code fences pair up, whether trailing spaces drag at the end of lines. Problems like these may not affect how the article reads, but the diff and the rendering will go wrong.

Let's paste the config whole, 29 lines, verbatim against the file at the repo root:

```json
{
  "default": true,
  "MD013": false,
  "MD024": {
    "siblings_only": true
  },
  "MD033": false,
  "MD041": false,
  "MD012": {
    "maximum": 3
  },
  "MD004": {
    "style": "dash"
  },
  "MD007": {
    "indent": 2,
    "start_indented": false
  },
  "MD010": {
    "code_blocks": false
  },
  "MD001": false,
  "MD025": false,
  "MD035": false,
  "MD036": false,
  "MD046": false,
  "MD060": false,
  "MD014": false
}
```

Read it the same way as a workflow: default true turns the official rule set on entirely, the entries below are the repo's overrides of individual rules, false turns one off, and an object form narrows the condition. Let's pick a few interesting ones and read them.

MD013 is the line-length limit; the reason for turning it off is easy: for mixed Chinese-English paragraphs, capping line length at one universal number doesn't fit. MD041 requires the first line of a file to be a heading; every article in this repo starts with frontmatter, so it is naturally false here, and we turn it off. MD024 handles duplicate headings; the repo narrows it to siblings_only: siblings just can't share a name, so different sections each having an "Example" subheading doesn't bother it.

MD012 limits consecutive blank lines to at most 3. MD004 sets the list-marker style, unified to dashes. MD007 handles nested list indentation, set to 2 spaces per level. MD010 checks for hard tabs inside code blocks; the repo sets code_blocks to false, so indentation inside code blocks is exempt, because indentation in code is often semantic. The remaining off switches each have their own reason; look them up by number in markdownlint's official docs, where each rule has a name and a description, with sources collected in the references.

Typesetting stands as a layer of its own for the same reason as [Formatting and automation][format] in chapter 5 — we already recognized it there: don't make the reviewer spend eyesight on right-and-wrong a machine can judge. Which list marker to use, one blank line more or less — going back and forth writing review comments for that isn't worth it; put it in the config, the machine sweeps it flat in one pass, and human attention goes to the content itself.

Let's also recognize the tools themselves; the repo has two from the same source: pre-commit runs markdownlint-cli locally, and CI's lint.yml runs the markdownlint-cli2 action. They are two different command-line tools with the same rule numbering, reading the same `documents/.markdownlint.json`; one pass at local commit, another pass in CI, and the readings are consistent.

::: tip Only check one file
If a whole-repo scan feels slow, put a single file's path after `markdownlint --config documents/.markdownlint.json` and it checks only the files on that path, still reading `documents/.markdownlint.json`. We change one article and check one article, much faster.
:::

### frontmatter validation: the metadata layer

The second job in lint.yml is called validate-frontmatter and runs `scripts/validate_frontmatter.py`. What it checks is the metadata block between the two three-dash lines at the top of each article. Three fields are required — title, chapter, order — and missing one reports an error. chapter has to fall between 0 and 100, order can't be negative. difficulty only accepts three levels, beginner, intermediate, advanced, and anything off the list is an error. tags get checked one by one against a whitelist, and anything off it is recorded as a warning. The article you are reading right now has one of these blocks at the top, and the two earlier articles in this chapter each have one too.

Metadata deserves a job of its own because the site's structure leans on it. The sidebar's order reads order, chapter placement reads chapter, the tag index page reads tags. Get a field wrong and the article body may read perfectly normal while the site's navigation goes crooked. Let's say clearly what this layer guards: the quality of the site's back-end data, which has nothing to do with whether an article looks good.

The tags whitelist has a single source of truth: `scripts/tags.json`. The validation script imports the whitelist from `scripts/tags.py`, content-quality's checkers import the same module, and the site's tag index generator reads the same JSON. Add a tag by changing one place, and all three consumers sync automatically. This design came out of a historical lesson; let's relay the module comment from tags.py: in the early days two whitelists each minded their own and got out of sync, content-quality's CI failed, and a single source of truth was established to root that out.

The validation's scope, too: the script runs the whole repo at once and takes no file argument; the pre-commit setup is a whole-repo pass. Navigation pages like index.md are exempt, and two site tool pages, tags.md and bookmarks.md, are on the exempt list; they aren't articles, and their metadata structure differs from a body's.

There's an easily overlooked precondition for running the validation: field checks rely on pyyaml to read YAML. If pyyaml is missing from the environment, the script doesn't error; it degrades to checking boundaries only, and field contents can't be checked — the install script has a specific note about it. Locally we use the repo's own `.venv`, PyYAML is in place, and this layer won't quietly loosen.

### check_quality.py: the content layer

The third layer covers the most. content-quality.yml, 33 lines, the shortest of the six workflows; let's paste it whole, verbatim against the repo:

```yaml
# Content Quality Workflow
# Runs comprehensive quality checks on documentation Markdown files

name: Content Quality

on:
  pull_request:
    paths:
      - 'documents/**/*.md'
      - 'scripts/check_quality.py'
      - 'scripts/tags.py'
      - 'scripts/tags.json'
      - '.github/workflows/content-quality.yml'

jobs:
  quality-check:
    name: Quality Check
    runs-on: ubuntu-latest

    steps:
      - name: Checkout repository
        uses: actions/checkout@v4

      - name: Set up Python
        uses: actions/setup-python@v5
        with:
          python-version: '3.11'

      - name: Install dependencies
        run: pip install pyyaml

      - name: Run quality checks
        run: python3 scripts/check_quality.py documents/
```

The structure lines up exactly with article 1's three-part skeleton; let's pick out where it differs. on carries paths, a list of five: all markdown under documents, the two scripts check_quality.py and tags.py, one data file tags.json, plus the workflow file itself. Doc changes wake it, changes to its own scripts wake it too — after a checker upgrade, the PRs it gates get a rerun, an arrangement whose shape you saw in build-examples.yml. Four steps: checkout, install Python 3.11, install pyyaml, run `python3 scripts/check_quality.py documents/`. The documents/ at the end of the command is the scan scope, the whole doc tree is its territory.

check_quality.py is 603 lines in full, with seven checkers lined up inside. Which ones run by default is decided by a list in the source; let's pull lines 473 to 485 of the original file:

```python
    # Initialize checkers that need root context
    int_link_checker = InternalLinkChecker(directory)
    img_checker = ImageReferenceChecker(directory)

    checkers: List[QualityChecker] = [
        FrontmatterChecker(),
        CodeReferenceChecker(),
        int_link_checker,
        # ExternalLinkChecker is expensive; skip unless explicitly requested
        TagConsistencyChecker(),
        img_checker,
        ReadingTimeChecker(),
    ]
```

There's no ExternalLinkChecker in the list; the comment spells out the reason: expensive, skipped by default, runs only when explicitly requested. CI runs exactly the checkers in the list, and the external-link check isn't among them — record that fact as it is.

Let's take the seven checkers one at a time, a subsection each, noting whether each reports an error or a warning.

#### FrontmatterChecker: the aggregated version of metadata

The metadata check happens again in the quality report. Missing one of the required title, chapter, order records an error; missing either recommended field, description or tags, records a warning; chapter's range, order's sign, difficulty's level get checked here too. The division of labor with the lint.yml pass, let's point it out: validate_frontmatter.py is a standalone script you can run locally and in pre-commit by itself. This pass goes along with the quality report, so one output also carries metadata problems, and the penalties the two places give the same thing still differ — the tags subsection is exactly the example.

#### CodeReferenceChecker: code references

Tutorial articles grow together with the code repo, and the body is full of links pointing at code files. This checker pulls out, one by one, links whose address carries `code/` or a suffix like `.cpp` or `.h`, resolves the relative path against the article's directory, records an error if the file doesn't exist, and reports the line number of the line the link is on. It also recognizes a snippet-inclusion form the repo doesn't use, so we won't go into it.

#### InternalLinkChecker: internal links

Relative links between articles, break one and the reader lands on an empty page. When this checker starts, it registers all the markdown and images in the scan scope into an index, then checks the article's relative links one by one, recording an error for anything the index can't match. It recognizes both of VitePress's shorthand forms: a link without a suffix gets .md added and checked. A link written as a directory gets that directory's index.md checked. Links written inside code blocks aren't checked; a code block is an example, not a signpost.

What's registered in the index isn't only markdown articles; images like png, jpg, svg are in the index too, and links pointing at images get checked the same way. Whichever directory you scan, the index is built on that directory; when we self-check locally we pass documents/, and it's aimed at the whole doc tree.

#### ExternalLinkChecker: external links

The external-link check sends one HEAD request to each http link, with a ten-second timeout, and records a warning if it can't open or the status code reaches 400 or above. It only warns, never errors: whether an external site lives or dies isn't the repo's business — site redesigns and articles moving aren't up to a contributor. You saw in the earlier source excerpt that it isn't in the scan team by default; it runs only with the `--check-external` argument.

Not running it in CI saves machine time, and leaves a gap: external dead links don't block a PR, and the site can carry links that don't open. Let's point out that gap; your own project can put `--check-external` in a scheduled task for a full check now and then, while daily PRs stay light.

#### TagConsistencyChecker: tags

frontmatter's tags get checked one by one against the whitelist, and anything off it records an error. This item is exactly the example of the two places reading differently: validate_frontmatter.py records an unrecognized tag as a warning, the checker here records an error. That's the repo as it stands, and we record it as it is — when you contribute, prepare for the stricter side and pass both.

#### ImageReferenceChecker: images

Image checking has two more layers than link checking; let's look at each. The first layer follows the link route: the referenced file has to really exist, and a missing one records an error. The second layer looks at format and size: an extension off the common list records a warning — png, jpg, jpeg, gif, svg, webp, drawio all count as common. A single image over 2MB also records a warning; a big image straight into an article makes the page load suffer along with it. It also gives a pass to video and image resources embedded in HTML tags; the writing changes, the checking doesn't.

#### ReadingTimeChecker: reading time

For articles that declare reading_time_minutes in frontmatter, it converts by word count: 300 Chinese characters per minute, 200 English words per minute, code blocks at half speed. If the declared value differs from the estimate by more than half, it records a warning reminding you that the declared time doesn't match the body's length. The script also has a `--fix` argument that rewrites this field from the estimate; it's the only thing the whole script can auto-fix, and other warnings it doesn't touch.

The scan scope has boundaries too, let's state them: navigation pages like index.md aren't in the scan, the images directory is skipped whole, and the checkers look at article bodies one at a time.

Let's sketch what the report looks like from the script's print statements; the numbers are made up, the format is consistent:

```text
============================================================
Content Quality Report
============================================================
Files scanned:  217
Issues:         2

ERRORS:
------------------------------------------------------------
  [internal_link] documents/vol7-engineering/chapter06-ci-release/04-x.md:42 - Broken internal link: [上一篇](03-none.md)
  [image_reference] documents/vol1-fundamentals/ch01/01-start.md:8 - Image not found: ../images/missing.png

Result: FAILED (2 issue(s))
```

In the square brackets is the checker's name, then file and line number, then an English description at the end. When everything passes it also says so directly, closing with an All checks passed line; the report you see in a local self-check has the same shape as in the CI log. The numbers are our invention, the format is copied from the print statements, and one local run will line up.

How a quality check counts as passing or failing is answered by the script's closing logic: errors and warnings added together, and as long as the sum isn't zero the process exit code is 1, the workflow step fails along with it, and the PR shows a cross. This layer blocks even warnings: an oversized image, a wildly off reading time, both get held outside the merge. Stricter than markdownlint, and that's a design choice: small typesetting flaws affect how things look, while a broken reference or a missing image affects a path readers will actually click.

The three layers' division of labor is complete here. markdownlint guards typesetting; right-and-wrong that machines judge well and opinions unify easily goes to it. validate_frontmatter.py guards the shape of the site's back-end data; one field off and a stretch of navigation goes crooked. check_quality.py handles relations between content — links, references, images, tags, all checking whether file and file line up. Which layer failed, the log tells you which layer to fix; the three layers don't cover each other's shifts.

### Using this article as a sample

The metadata check happens to have a ready sample: this article you are reading. Between the two three-dash lines at the top, title holds the article title, and the big heading on the body's first line matches it word for word. chapter holds the volume number; every volume seven article writes 7. order holds the article's position in the chapter; this is the 4th, so write 4 — that's how the three required fields are used.

tags has four: host means the platform doesn't matter, cpp-modern and advanced mark topic and difficulty, and `实战` marks the content type, all on the whitelist, and TagConsistencyChecker matches them one by one. prerequisites and related are optional fields for site navigation; missing them doesn't block, and when written the reader can follow the links back to where things came from — we filled them the way existing articles in the repo do.

reading_time_minutes declares 20, and ReadingTimeChecker checks it by its own conversion method, reminding only when the deviation passes half. We set the declared value by what comparable articles conventionally use; how far the conversion deviates, the first CI run on this draft will show.

If a contribution comes from the community, there's also a contributors field for credit, a GitHub username plus a role, which a maintainer fills in while organizing. Missing it doesn't error; the page shows the source of the earliest git commit, also documented. When you contribute, fill it in like this article; which item falls to which checker, this article has covered it all — whatever you get wrong, the log points out the location for you.

## Compilation checks for the C++ examples

The doc site isn't all markdown. The code examples the articles teach live under code/, as standalone CMake projects; the articles reference and explain them, and if a project won't build, what the article teaches is something that can't be built. This kind of check doesn't fall to the three doc layers, it falls to build-examples.yml, which article 2 read closely; we point back rather than retell: four jobs, four build lines — host, MSVC, MinGW, STM32 cross-compilation. paths narrows the trigger range quite a bit: projects under code, build scripts, the workflow file itself, plus one submodule, just those.

The role of paths on this loop deserves a sentence of its own: for a docs-only contribution, none of the four build lines moves, and machine time goes to PRs that actually touch code. Conversely, a contribution that touches code/ can't dodge the doc checks either: lint.yml and build-check.yml don't filter on paths and get to work as usual. Each side guards its own grounds; let's put them side by side: the three doc layers look at what you wrote and whether links and references line up with the repo. Example compilation looks at whether the code you teach compiles. The two layers together are this repo's definition of a tutorial article's quality: the article is written per the conventions, links and references point at files that really exist, and the code it teaches really compiles. Without either layer, a tutorial can teach wrong.

Compilation cost is managed too. ccache stores the compilation cache so the parts that hit don't get rebuilt; the key and fallback were covered in article 2. The cache and the paths filter together hold the cost down, and the effect we see is that heavy work spends machine time only on changes that need it.

## How the loop closes

Let's walk the journey again from the checks' viewpoint. The PR opens, the three doc layers and the site build hang on at the same time; if one item goes red, the log points at the specific file and line and you fix it. Fix it, push, checks rerun, ticks and crosses settled, the reviewer merges. The new commit on main wakes deploy.yml: site build, publish, and the content on GitHub Pages turns over. The whole circle completes, and every page that appears on the site is the version that passed the checks.

The loop's gatekeeping position is before the merge, and that's the biggest difference from chapter 5's local chain. Checks hang on the PR, the cross is in front of the reviewer, anyone who opens the page sees it. After content merges into main these checks don't run again; the release line takes over. So we say: for a draft to get on the site it has to get through the checks inside the circle, and the site never shows something that failed them. GitHub's repo settings can also make "checks must pass" a hard condition for merging; that layer belongs to the settings page, not the workflow file, so this article's scope stops at what the files show.

The commands CI runs all run locally, and that's the part of the loop that saves time. markdownlint uses the same `documents/.markdownlint.json`, validate_frontmatter.py and check_quality.py are both repo scripts, and one command locally brings them up. Run through them locally before contributing; it costs a few minutes, and in exchange for one CI round trip you hang one fewer cross and keep the PR page clean.

::: tip The local self-check commands
Run the pre-contribution self-check the way CI does: `python scripts/check_quality.py documents/`, plus `python scripts/validate_frontmatter.py`. CI uses Python 3.11 with pyyaml, locally we use the repo's own `.venv`, consistent readings. The markdownlint pass is already in the repo's pre-commit config; after `pnpm hooks:install`, it runs automatically at commit. check_quality.py isn't on the pre-commit list, so before contributing you have to remember to run it yourself.
:::

### The local loop's family photo

The local loop isn't only markdownlint. `.github/.pre-commit-config.yaml` lines up the automatic checks before commit; let's pull out the two sections related to docs. The markdownlint section, lines 4 to 11 of the original file:

```yaml
  # Markdown linting
  - repo: https://github.com/igorshubovych/markdownlint-cli
    rev: v0.38.0
    hooks:
      - id: markdownlint
        args: ['--config', 'documents/.markdownlint.json']
        files: '^documents/.*\.md$'
        exclude: '^documents/.*\bindex\.md$'
```

The frontmatter validation lives in the local section of the same config; let's pull out lines 29 to 34 of the original file:

```yaml
      - id: validate-frontmatter
        name: Validate frontmatter
        entry: node scripts/run_python.mjs scripts/validate_frontmatter.py
        language: system
        files: '^documents/.*\.md$'
        pass_filenames: false
```

pass_filenames is written as false, so the arguments take no single file, and every run checks the whole repo. There are members beyond docs in the team: clang-format handles C++ source formatting, trailing-whitespace and end-of-file-fixer clean line ends and file ends, check-added-large-files blocks new files over 1500KB, check-yaml checks the syntax of YAML under `.github/`. Install once with `pnpm hooks:install`, and this whole team runs one by one on every commit.

[GitHub Actions basics][basics] put forward the phrase "both circles turn": the local circle is fast, the author's own feedback. The CI circle is everyone's floor; whoever didn't run the local circle, it catches. The division of labor between the two circles is more concrete in this loop: markdownlint and frontmatter validation are in pre-commit and run automatically at commit, so the local loop doesn't rely on your memory. check_quality.py is voluntary locally and mandatory in CI, and the whole repo's quality floor is guaranteed by CI. When you build a quality loop for your own project, split it by this thinking: let the local circle run the cheap checks more, and hand the floor everyone must pass to CI.

Local passed, CI still red — contributors hit this all the time. There's basically one most common reason: check_quality.py isn't on the pre-commit team, so it didn't run locally, CI ran it for you, and broken links, oversized images, off-list tags only surface at CI. Make the two commands in the tip above a habit, and that kind of cross gets digested locally.

After red, how to fix — let's match the report to the fix: markdownlint errors carry a line number and rule number, look at the doc and you can fix it once you see the requirement. A broken link reports the file and line; if the file the link points at got renamed, bring the link up to the new name. Oversized image, compress its size and commit again. reading_time way off, run check_quality.py once with `--fix` and the field corrects itself. Every kind of error carries a location, so fixing doesn't need guessing.

The three checks don't wait on each other; lint.yml's two jobs run in parallel, and the three workflows each run on their own triggers, so which finishes fast or slow depends on each one's work. On the PR page that's just a few statuses each turning on its own; we wait until they're all settled before judging, and that parallel relation was covered in article 1.

Not one step on the loop relies on memory: checks are triggered by events, publishing is triggered by merge, fixing is guided by logs. The gap chapter 5 left — a local hook can't govern other people — gets filled in this loop; we all go through the same set of checks, and everything that appears on the site has passed them, including your contribution.

### Moving the loop back to your own project

The loop's shape can be moved; let's line up the method. To start, copy the lightest thing from lint.yml's skeleton: one job, checkout plus a run, running whatever check command your project already has, and it runs as soon as a PR opens.

Once there are more checks, split by paths; copy the list-writing style of build-examples.yml and content-quality.yml — doc changes to doc checks, code to code, neither spinning idle.

If you have publishing work, tighten by deploy.yml's shape: the trigger writes only push to main, add one line of concurrency for queueing control; publishing is always more careful than validation, so follow article 2's comparison.

Once it's running, look back and compare with this repo's six: which filters are narrower, which checks go further, each has its own project background. The shape is general, the list is yours, add and remove by what your project needs.

## Chapter 6 ends here

Four articles gathered up. Article 1 laid the skeleton, the workflow directory, triggers, jobs and steps, and after reading it you can write your first file. Article 2 read cases: how six real workflows are organized, with paths, needs, if, matrix and those design decisions all in there. Article 3 covered release: continuous delivery and versioned release after merging into main, and tag practice belongs to it too. The article 4 you are reading gathers how contributed content gets screened into the loop. The chapter's landing point is one place: checks and publishing both live in the repo, they move with the code, and neither depends on anyone's memory.

Further on, volume seven moves into practical topics by plan: config files and logs, taking real libraries to string the tools this volume accumulated into use. What the articles will look like — when they are written they will be in place; the [chapter index][ch06-index] has the list, and we will keep going then. There's also a quick-reference table from the contributor's viewpoint; in the community section's [contribution guide][cookbook], what each of the two layers checks and which command to run locally to get ahead are all listed.

## Accompanying example

This article adds no new example; the teaching material is the repo's own files. Let's say one line for each of the six workflows, with line counts taken from the original files:

- lint.yml, 46 lines, markdownlint plus frontmatter validation, guarding typesetting and metadata.
- content-quality.yml, 33 lines, the workflow that runs the seven checkers, pasted in full in this article.
- build-check.yml, 54 lines, site build validation, also runs on doc-change PRs.
- build-examples.yml, 246 lines, four-line example compilation, paths keeps docs-only changes outside.
- deploy.yml, 82 lines, push to main means publish, the loop's closing step.
- pdf.yml, 700 lines, PDF typesetting, moves only with a label or manual parameters, the furthest from daily contribution.

One thing to practice: build a minimal quality loop in your own project, markdownlint plus one PR-triggered workflow, then deliberately commit a link pointing at a nonexistent file and watch how the check goes red and the log points the way. All three of this repo's check commands can move into your project and be reused; put the config and scripts where the repo puts them. You can also move content-quality.yml whole into your own project, change paths to your own doc directory, and put check_quality.py and the tag data where the repo puts them, and a quality check suite is ready.

## On reproducible output

Let's state the factual basis clearly. The YAML pasted into the body comes from `.github/workflows/content-quality.yml`, 33 lines, verbatim. `documents/.markdownlint.json`, 29 lines, also verbatim, with line counts taken from the original files. The checker list, whether each reports error or warning, external-link checks not running by default, warnings also counting as failure — these come from the original scripts/check_quality.py, 603 lines, scanned 2026-12-01. The single-source-of-truth statement for tags comes from scripts/tags.py's module comment, and the pre-commit list comes from `.github/.pre-commit-config.yaml`.

The run layer isn't measured: we can't reach GitHub's runners; content-quality's actual run on a real PR, the markdownlint action's output style, the external-link check's duration — none of it have we run, so the body doesn't take run results as fact. The specific behavior of markdownlint's rules comes from the official docs; we didn't flip each rule on and off locally to compare. The release chain's details belong to [Version Management and Releases][release]; this article only points back.

One word on the tools' scope: markdownlint and markdownlint-cli2 are two tools, and the body only asserts that they read the same `documents/.markdownlint.json` and share rule numbering; each version's behavior wasn't measured. Behavioral assertions about check_quality.py are as of the 2026-12-01 source, and after the script updates, the new source governs.

## References

- [GitHub Actions official docs][actions-docs], the main entrance for trigger events and workflow structure.
- [Workflow syntax reference][actions-syntax], the entries for on and paths filtering.
- [markdownlint][markdownlint-docs], the umbrella repo for the rule set; each rule has a number and a description.
- [markdownlint rule list][markdownlint-rules], where each MD number in `documents/.markdownlint.json` comes from.
- [markdownlint-cli2-action][mlc2-action], the official action lint.yml references.
- [markdownlint-cli2][mlc2], the other command-line tool CI uses, its rule numbering and config format in the same lineage as markdownlint.
- [Contribution guide][cookbook], the community section's two-layer check quick reference, written from the contributor's viewpoint.

[basics]: 01-github-actions-basics.md
[cases]: 02-workflow-case-study.md
[release]: 03-versioning-and-release.md
[format]: ../chapter05-code-quality/03-format-and-automation.md
[ch06-index]: index.md
[cookbook]: ../../community/dev/03-contribution-cookbook.md
[actions-docs]: https://docs.github.com/en/actions
[actions-syntax]: https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-syntax
[markdownlint-docs]: https://github.com/DavidAnson/markdownlint
[markdownlint-rules]: https://github.com/DavidAnson/markdownlint/blob/main/doc/Rules.md
[mlc2-action]: https://github.com/DavidAnson/markdownlint-cli2-action
[mlc2]: https://github.com/DavidAnson/markdownlint-cli2
