---
title: "What belongs in config"
description: "Opening article of the practice topic. Starting from a greeting hard-coded in the source, it explains why configuration files appeared: changing a value without recompiling, one codebase serving several configurations, and secrets staying out of the repository. Then it reads through common configuration formats and takes a greet.yaml from the top down, picking out YAML's mappings, sequences, nesting, scalars, and comments"
chapter: 7
order: 1
tags:
  - host
  - cpp-modern
  - beginner
  - 入门
difficulty: beginner
platform: host
reading_time_minutes: 15
prerequisites:
  - "vol7 ch00 01: From a single file to using a library"
  - "vol7 ch00 03: A C++ Project from Code to Delivery"
  - "vol7 ch06 01: GitHub Actions basics"
related:
  - "CMakePresets.json — from the old cmake -D way to reproducible --preset builds"
  - "Dependencies and the C++ standard — modern ways to write find_package and cxx_std_NN"
  - "Reading it in: reading config with yaml-cpp"
translation:
  source: documents/vol7-engineering/practical01-bootstrap-with-config-file/01-what-belongs-in-config.md
  source_hash: 4092572959c94daa18b8bd408a701610cc1c53d9ef5e59468579b1d04ede0e9c
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 5899
---

# Let's get off the ground with configuration files

All right, so let's start with configuration files. I picked this topic because making a project configurable is an important way to decouple it from hard encoding.

> An agent is, at heart, an extremely efficient code-writing tool. If we scatter logic everywhere, an agent will inevitably burn a large number of tokens retrieving and sorting out that logic. So making a codebase configurable fits engineering intuition and can greatly speed up debugging and feature work. Be Tidy Man!

# What belongs in config

## Change one value, and you recompile

There's a greeting program whose greeting, "你好", is written directly into the source, so it says that one line to everyone. Hard-coded means the value appears directly in a source statement, and the only way to change it is to change the source; the formal word for it is hard coding (Hard Encodings). The product side wants "你好" replaced with "早上好", so let's walk the change through: open the source, find the line with the greeting, type in the new words, save, go home.

The change itself is done at that point, in under a minute. Everything after it has nothing to do with the greeting, yet because the value lives in the code you can't skip a single step. Rebuild: compile the source again to get a new executable. Redeploy: get the new executable to the people using it so they can replace the old one.

The cost of shipping varies by program. A desktop tool makes every user download and reinstall; a server program needs ops to redeploy. The more people use your program, the more of a hassle this step is.

The reason you can't avoid it lies in how C++ works. What we change is the source; what runs is compiled machine code. Swap the words in the source and the old executable still holds the old words. Without a rebuild, the change never reaches the program. This has nothing to do with whether the toolchain is pleasant to use; every compiled language works this way.

And that's still just a small program for one person. In a real project we stack three more layers on top, and each one comes up every day.

The first layer: when someone actually needs the change, the person asking is probably not a C++ programmer. Usually they're ops, QA, or product. Asking them to open a compiler and edit source is unreasonable. Risk control and permissions alone are enough to give you a headache. And they might edit something they shouldn't, which makes tracing the problem painful.

> Let's count what it takes them to change three characters. Install a build toolchain, pull the repository, find the right spot in the source, edit without breaking any other character, and run a build. None of that has anything to do with their day job. Most likely what reaches you in the end is: what is this thing you built, I can't even change one thing without a hassle.

There's plenty of room to get it wrong, too. One misplaced quote and the whole project stops compiling, and the error messages aren't written for non-programmers either, so a product colleague will most likely get stuck right there.

The second layer is one codebase running in many places. Deploy the same program to ten machines, and each machine's address, name, and switches are different. With values hard-coded, we either build ten versions or build again every time we change one.

Take a setup that's common in development. At development time you connect to the local database; in production you connect to the production database. Same program, different address. With the value hard-coded, development and production can't share one executable.

We don't want either road. Build ten versions and ten nearly identical executables are all but indistinguishable; which one goes to which machine lives in someone's head, and a mix-up isn't visible. Change and rebuild every time and every deployment goes through the full pipeline again, with the first layer's trouble repeating word for word.

The third layer is secrets ending up in the code. Put the database password in the source, commit the source to the repository, make the repository public, and the password becomes public with it. Look at the three steps together: none of them is a mistake, every one is a routine action.

The third layer has a ready-made test, from the Config section of 12-factor<RefLink :id="1" preview="Adam Wiggins, The Twelve-Factor App, III. Config, 2017" />. Let's bring out the original sentence:

> A litmus test for whether an app has all config correctly factored out of the code is whether the codebase could be made open source at any moment, without compromising any credentials.

12-factor translates literally as the Twelve Factors; it's a checklist for applications deployed on servers, and this test holds for any program. You can ask yourself: can this code go open source at any moment without leaking any credentials? Credentials are passwords, keys, tokens — things only the program itself should know. If the answer is yes, the configuration has already moved out of the code.

Let's apply it to the greeting program from the start. The greeting is hard-coded, so open-sourcing it leaks nothing and the test passes all the same. But passing only says nothing leaks; it doesn't say hard-coding is right. Hard-coded values differ in weight: a hard-coded greeting is just inconvenient, a hard-coded password is an incident, and the fix is the same either way.

With the three layers stacked, we can define a configuration file. Configuration means arrangement, settings; a configuration file is a file that writes down how a program should be set up. More precisely, some values in a program change, and they change on a different rhythm and for different reasons than the code. Change the code once and you rebuild and retest; change a value once and you've swapped a string.

We move the changing values out of the code into a separate file, **and the program reads it only when it runs. Each value in the file is called a configuration item**.

> Aha, see that? We've tied together what we learned: file I/O from the standard library!

Let's look a bit longer at "read only when it runs". Most programs open the file at startup, read the values into memory, and from then on use them just like values written in the code. Change the file and the next start picks up the new values; the program itself hasn't changed by a single byte.

Looking back, each of the three layers got an answer. Changing configuration needs no recompile: ops and product open the file and edit it, without opening a compiler.

One codebase, many configurations: ten machines share the same executable, each reading its own file, and we no longer have to remember which file goes to which machine.

Secrets stay out of the repository. The password goes in a configuration file outside the repository, kept by whoever deploys, and the 12-factor test gets a yes.

The repository itself has a ready example of what changing a value without rebuilding looks like: the site project's own `package.json`. It has nothing to do with C++; it's read by the package manager pnpm. Let's look at the first 20 lines, an excerpt:

> PS: this JSON is an excerpt. A friend asked me why the JSON isn't closed — right, it isn't; there's an opening brace and no closing one. Keep that in mind when you write your own, and you can read the package.json in our GitHub project for reference. It's not much of a read, but once you get it, come do big frontend with me (lol).

```json
{
  "name": "tamcpp-exp-vitepress",
  "version": "0.10.0",
  "private": true,
  "type": "module",
  "packageManager": "pnpm@11.18.0",
  "scripts": {
    "dev": "pnpm build:theme && tsx scripts/build_asm_playground.ts && vitepress dev site",
    "check:links": "node scripts/run_python.mjs scripts/check_links.py",
    "build:theme": "tsx scripts/build_theme_tokens.ts",
    "build:asm": "tsx scripts/build_asm_playground.ts",
    "build": "pnpm check:links && pnpm build:theme && pnpm build:asm && tsx scripts/build.ts",
    "build:single": "pnpm check:links && pnpm build:theme && vitepress build site",
    "pdf": "tsx scripts/pdf/cli.ts",
    "pdf:list": "tsx scripts/pdf/cli.ts --list",
    "test:pdf": "tsx --test scripts/pdf/test/*.test.ts",
    "test:judge": "tsx --test site/.vitepress/theme/utils/judge.test.ts site/.vitepress/theme/utils/quiz-data.test.ts",
    "test:weekly": "tsx --test site/.vitepress/theme/utils/weekly.test.ts site/.vitepress/theme/utils/cpp-check.test.ts",
    "test:community": "node --import tsx --test site/.vitepress/config/article-contributors.test.ts site/.vitepress/config/community-manifest.test.ts",
    "test:theme": "node --import tsx --test site/.vitepress/theme/theme-runtime.test.ts",
```

`"private": true` and `"version": "0.10.0"` are two values. Go through the commands in the `scripts` section one by one and none of them mentions either. Change the version number or change the value of `private`, and not one character of the commands has to move.

Take a look at the full file to check. `version` and `private` each appear once, both in the first 5 lines, and neither the dependency versions nor the scripts below refer to them.

It holds values, and pnpm rereads it every time it runs, so it is a configuration file for the site project. The file is written in JSON and has nothing to do with C++, but the principle we're explaining is the same one: keep values outside the code and changing a value no longer means producing the program all over again.

## What a configuration file looks like

What a configuration file looks like is decided by its format; we'll go through the formats in a moment. Before that, hold on to one point: configuration files hold values.

The order of steps and the direction of branches are logic; write them in YAML and they're still code. The repository's workflows are like that: they're GitHub Actions pipeline definition files, yet what they write down is what to do and what to do after — pull the code, install Python, run the checks, step after step. Reorder them and the pipeline behaves differently, so changing a workflow has to be treated like changing code.

A configuration file answers only "what value", never "how". The criterion stops there; we won't expand it into a full decision procedure.

There are several formats; we'll look at the two common ones, pasting a real snippet from the repository for each.

For YAML, we'll take the first 11 lines of `.github/.pre-commit-config.yaml`:

```yaml
# Install with: pnpm hooks:install

repos:
  # Markdown linting
  - repo: https://github.com/igorshubovych/markdownlint-cli
    rev: v0.38.0
    hooks:
      - id: markdownlint
        args: ['--config', 'documents/.markdownlint.json']
        files: '^documents/.*\.md$'
        exclude: '^documents/.*\bindex\.md$'
```

Hierarchy is shown by indentation, and indentation is the leading spaces. `repos` is a top-level key with a list under it; in the list you can see one entry, and the entry has three items: `repo`, `rev`, and `hooks`.

Follow the spaces down. The entry is indented two spaces more than `repos`; `rev` and `hooks` line up with `repo` after the dash and belong to the same entry. `hooks` has another list under it, whose entries start with a dash indented two spaces more than `hooks`, and `id`, `args`, `files`, `exclude` follow the dash. No braces and no square brackets anywhere; the hierarchy is written entirely in indentation.

A hash starts a comment, running from the hash to the end of the line. Line 1 tells maintainers how to install the hooks; line 4 explains what the entry below does. We readers rely on those two lines to make sense of it, and machines skip them.

For JSON, we'll take the first 8 lines of `documents/.markdownlint.json`:

```json
{
  "default": true,
  "MD013": false,
  "MD024": {
    "siblings_only": true
  },
  "MD033": false,
  "MD041": false,
```

JSON's hierarchy doesn't come from indentation but from braces and brackets. The value of `MD024` is a small object wrapped in braces, with `siblings_only` inside. Those leading spaces are for humans: delete them all and the file stays valid with the hierarchy unchanged.

It's easy for machines to read, but it can't carry comments; the JSON spec has no such thing as a comment. Go through all 29 lines of `documents/.markdownlint.json` from top to bottom and there's not one comment. What each rule number governs is written nowhere in the file, so readers have to look up markdownlint's rule documentation separately.

Let's settle the terms. In both snippets above, the name left of the colon is the key and the one on the right is the value; YAML and JSON both say it that way. Hierarchy means another key and value nested inside a key's value.

Environment variables and command-line arguments are also sources of configuration; this article won't go into them. Let's put the two formats into a small table:

| Format | How hierarchy is shown | Can carry comments | Example in the repository |
| ---- | -------------- | -------------- | ------------------------------------ |
| YAML | Indentation | Yes, hash to end of line | `.github/.pre-commit-config.yaml` |
| JSON | Braces and brackets | No | `documents/.markdownlint.json`, `package.json` |

There's more than one format; which to use depends on who edits and who reads. Configuration files are mostly edited by people, so YAML, which allows comments and doesn't make anyone memorize punctuation, is often chosen — and it's what we'll read next.

## Reading a greet.yaml all the way down

The example file is called `greet.yaml`, configuration for a greeting program, and it sits in the companion example directory; its location is at the end of the article. We'll paste the whole file below, and every concept that follows points back to one of its lines rather than to a separate snippet:

```yaml
# greet 的配置：问候语、重复次数、默认问候名单、输出开关
greeting: 你好
repeat: 2

default_recipients:
  - 小明
  - 小红
  - 小刚

output:
  color: true
```

Read in, the whole file is a tree. As for what can be in a tree, chapter 1 of the YAML spec<RefLink :id="2" preview="YAML 1.2.2 spec, chapter 1 Introduction to YAML" /> gives three primitives; let's bring out the original sentence:

> There are many kinds of data structures, but they can all be adequately represented with three basic primitives: mappings (hashes/dictionaries), sequences (arrays/lists) and scalars (strings/numbers).

Mappings, sequences, scalars: a YAML file contains only these three things. Take greet.yaml and walk in from the top, naming them one by one.

Let's make the tree concrete. The root is the whole file; four branches split off the root, the four keys. `greeting` and `repeat` each carry a value, `default_recipients` carries three names, and `output` splits again into a small branch carrying `color`.

Look at the comment on the first line: it lists what the four keys do — greeting, repeat count, default recipient list, output switch. The key names are chosen by whoever writes the program; the file has exactly the keys the program needs.

Lines 4 and 9 are blank lines, there only to separate the three groups of settings; they aren't keys. We don't count them at the top level, and they leave no trace in the parsed result.

Start with mappings: a key-value pair written as a colon plus a space. Line 2, `greeting: 你好`, and line 3, `repeat: 2`, are mappings, key on the left, value on the right.

Have PyYAML (a YAML parser library for Python) read lines 2 and 3, and it gives `{'greeting': '你好', 'repeat': 2}`.

::: warning A space is required after the colon
`greeting:你好` is not a key-value pair. PyYAML reads it as a single string, and both key and value are gone. When you write by hand, you need all three: colon, space, value.
:::

Next, sequences: they're lists, each entry starting with a dash plus a space, one per line. The three names on lines 6 through 8 are a sequence; PyYAML reads `{'default_recipients': ['小明', '小红', '小刚']}`, where the square brackets hold a list of strings.

Look at line 5: nothing after the colon, and the value isn't on the same line but in the three lines below, indented one level. All three names belong to `default_recipients`, and the two extra spaces of indentation are what make that happen.

How many spaces of indentation YAML has no fixed requirement. greet.yaml uses two; we tried indenting the `color` line by four and PyYAML returned the same result.

Next, nesting: one level in is the next level down. The value of `output` is itself a mapping, indented two more spaces, with only `color: true` inside for now.

Follow the indentation for ownership: `color` belongs to `output`, and `output` belongs to the top level of the whole file. So the `true` on line 11 controls whether output is colored — exactly the output switch named in the first line's comment.

Finally, scalars: single values. `你好`, `2`, and `true` are all unquoted, and the parser infers the type from the spelling: written like a number it's a number, written like true it's a boolean.

Have PyYAML read the whole of greet.yaml and the result is:

```text
{'greeting': '你好', 'repeat': 2, 'default_recipients': ['小明', '小红', '小刚'], 'output': {'color': True}}
```

Look at `你好`: it comes out quoted, a string. `2` has no quotes, an integer. `true` turns into `True`, Python's spelling for a boolean.

Look again at the key names in the result. `greeting`, `repeat`, and the rest all come out quoted, so they're strings; keys are scalars too.

Count them: greet.yaml contains only three kinds of scalar — strings, integers, and booleans — and nothing else.

::: tip Booleans are written only as true and false
YAML 1.1 also reads `yes`, `no`, `on`, `off` as booleans; 1.2 doesn't. Point the same file at a different parser and the type of a value changes. We'll write only `true` and `false`, which both versions parse the same way.
:::

All the parsed results pasted above come from PyYAML 6.0.3, which implements YAML 1.1. greet.yaml uses only the part of the syntax that 1.1 and 1.2 parse the same way, so reading the same file with a parser that implements 1.2 should give the same result.

A comment starts at a hash and runs to the end of the line. The first line of greet.yaml is a comment, and we rely on it to know what the file is for. It's nowhere in the parsed result; it's written for the people reading the file, and when you write your own config you should do the same.

Let's bring out the original sentence on the purpose of comments from section 3.2.3.3 of the spec<RefLink :id="2" preview="YAML 1.2.2 spec, 3.2.3.3 Comments" />; the typical example it gives is exactly a configuration file:

> The usual purpose of a comment is to communicate between the human maintainers of a file. A typical example is comments in a configuration file.

The mappings, sequences, and comments we've gone through are all block style, using indentation and line breaks to show scope. Chapter 2 of the spec<RefLink :id="2" preview="YAML 1.2.2 spec, chapter 2 Language Overview" /> summarizes them in one paragraph; the original sentence goes:

> YAML's block collections use indentation for scope and begin each entry on its own line. Block sequences indicate each entry with a dash and space ("- "). Mappings use a colon and space (": ") to mark each key/value pair. Comments begin with an octothorpe (also called a "hash", "sharp", "pound" or "number sign" - "#").

The octothorpe in that sentence is the hash sign; hash, sharp, and pound in the parentheses are its other names in English. We don't need to bother with those names: a hash starts a comment, and that's enough to know.

## The file exists, but no program reads it yet

Back to the greeting program from the start. This article answered its problem: move the changing values into a configuration file, change a value without recompiling, serve several configurations from one codebase, keep secrets out of the repository. We've gone through the two common formats, YAML and JSON, and followed greet.yaml's indentation all the way down.

Turn back to the product side. Once the program learns to read the configuration file, switching to 早上好 means editing the words in the file and saving; no compiler to open. We're not there yet at the moment: greet.yaml is just a file, the program in the companion example doesn't read it, and the greeting is still hard-coded in the source.

As planned, the next article, "Reading it in: reading config with yaml-cpp", brings the first third-party library into the project and has the program read greet.yaml. That's all for this one.

## Companion example

Open `code/examples/vol7/practice-config/01-config-channels/greet.yaml` and you'll see the 11 lines pasted above. The same directory also holds `CMakeLists.txt` and `main.cpp`, the companion greeting program. This article doesn't need them; there's no program to run and nothing to build.

All parsed results come from PyYAML. To see them yourself, run the command below from the repository root; it uses the PyYAML installed in the repository's virtual environment:

```console
$ .venv/bin/python -c "import yaml; print(yaml.safe_load(open('code/examples/vol7/practice-config/01-config-channels/greet.yaml', encoding='utf-8')))"
{'greeting': '你好', 'repeat': 2, 'default_recipients': ['小明', '小红', '小刚'], 'output': {'color': True}}
```

The output you get matches what's pasted in the article character for character.

## References

The two external sources cited in the article are listed in the card below; the numbers match the reference markers in the text. The three repository files pasted in the article are taken word for word from the workspace as it stands, and the excerpt locations note their line counts. The companion example is at `code/examples/vol7/practice-config/01-config-channels/greet.yaml`, and the parsing command is in the previous section.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="Adam Wiggins"
    title="The Twelve-Factor App — III. Config"
    publisher="12factor.net"
    :year="2017"
    chapter="Store config in the environment"
    url="https://12factor.net/config"
  />
  <ReferenceItem
    :id="2"
    author="YAML Language Development Team"
    title="YAML Ain't Markup Language (YAML™) Specification, Revision 1.2.2"
    publisher="yaml.org"
    :year="2021"
    url="https://yaml.org/spec/1.2.2/"
  />
</ReferenceCard>
