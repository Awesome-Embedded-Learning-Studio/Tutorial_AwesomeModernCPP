---
title: "Write It Back"
description: "Add encode to convert<Settings> and turn the struct back into a node to write to a file: the fout and Emitter paths, where comments and unmodeled keys go, and when a program should write its own configuration"
chapter: 7
order: 4
tags:
  - host
  - cpp-modern
  - intermediate
  - 进阶
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 15
prerequisites:
  - "vol7 practical 03: Mapping into Your Own Struct"
related:
  - "Mapping into Your Own Struct"
  - "Reading It In: Parsing Config with yaml-cpp"
  - "What Belongs in a Config File"
translation:
  source: documents/vol7-engineering/practical01-bootstrap-with-config-file/04-write-back.md
  source_hash: f0f747b05059dda0e3e904a65bb577553e29b907b1c2dd1fcfa105b067b585c3
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 4909
---

# Write It Back

## Reading in is only half the loop

The previous two articles kept moving in one direction, reading greet.yaml into the program. Article 2, [Reading It in: Parsing Config with yaml-cpp](02-read-config-with-yaml-cpp.md), turned the file into a node tree and pulled values out with `as<T>`; article 3, [Mapping into Your Own Struct](03-struct-mapping.md), gathered the lookups scattered through main into `Settings` and wrote `decode` for `convert<Settings>`.

Every step on that chain only moved inward. Bytes in the file become nodes, nodes become struct members, and we get `Settings` in main, where changing it is a single line, `settings.greeting = argv[1]`.

The changed `Settings` stays in memory. As soon as the program exits, the change goes with it, so we have to turn the struct back into a node, write the node to a file, and save the changed configuration.

At the end of the convert specialization section in article 3, we mentioned that `convert` only had the `decode` half. Without `encode`, `as<Settings>()` still works, because it only uses `decode`. Only when we want to save `Settings` back to a file does `encode` get its turn.

This article fills in `encode`, runs an example that writes a file, and then lays out what writing back loses. Saving has a cost, and the cost is visible in the file.

The example is again at `code/examples/vol7/practice-config/04-write-back/`, three files: CMakeLists.txt, main.cpp, and greet.yaml. The greet.yaml we use is identical, character for character, to the one in the previous three articles, and the transcript below comes from it.

## Filling in encode for convert

`Settings` hasn't changed; it's exactly the same as in the previous article. Only `convert<Settings>` changes: it gains an `encode`, while `decode` stays as it was. Lines 8 through 39 of main.cpp hold the struct and the specialization; here's the whole thing:

```cpp
struct Settings {
  std::string greeting;
  int repeat = 1;
  std::vector<std::string> recipients;
};

namespace YAML {
template <>
struct convert<Settings> {
  static Node encode(const Settings& settings) {
    Node node;
    node["greeting"] = settings.greeting;
    node["repeat"] = settings.repeat;
    node["default_recipients"] = settings.recipients;
    return node;
  }

  static bool decode(const Node& node, Settings& rhs) {
    if (!node.IsMap()) {
      return false;
    }
    rhs.greeting = node["greeting"].as<std::string>();
    rhs.repeat = node["repeat"] ? node["repeat"].as<int>() : 1;
    if (const Node& list = node["default_recipients"]; list && list.IsSequence()) {
      for (std::size_t i = 0; i < list.size(); ++i) {
        rhs.recipients.push_back(list[i].as<std::string>());
      }
    }
    return true;
  }
};
}  // namespace YAML
```

`encode` has three assignments, writing the three members as three keys. Look at the first line: `node["greeting"] = settings.greeting` adds a `greeting` key to the empty node, with the value copied from the member. The `repeat` line is the same: assign an int, and the node holds an integer scalar.

The right-hand side of the `default_recipients` line is a `std::vector<std::string>`; after the assignment the node holds a sequence. In the run transcript each of those three names gets its own line, as we'll see below.

Look at the order of the keys: it matches the order of the three assignments. `output` has no corresponding member, so there is no line in `encode` writing it.

The two function signatures aren't symmetrical. `encode` takes a `const Settings&` and returns a `Node`. `decode` takes a node and a struct and returns a bool, handing success or failure back through the return value. Counting `Settings`, all three members have a corresponding node form, so `encode` has no failure branch and simply returns a node.

In the Tutorial's `Vec3` example, `encode` uses `node.push_back` to pack three doubles into a sequence<RefLink :id="2" preview="yaml-cpp Tutorial wiki, Converting To/From Native Data Types" />, because `Vec3` is a sequence in YAML. Our `Settings` is a mapping, so `encode` adds keys by name. The shape comes from the type itself; we follow the shape when we write it.

Turning `Settings` into a node leaves one step at the call site. Some people write `YAML::Node node = settings;`. We tried it and that line doesn't compile: the compiler reports `conversion from 'Settings' to non-scalar type 'YAML::Node' requested`, quoted verbatim.

The error comes from initialization. The line with `=` asks the compiler to find a conversion between `Settings` and `Node`; it can't, and that's the message. The example splits it into two lines and the build goes through; the written file has all three keys, so we can tell `encode` was called.

The example writes it on two lines; here they are:

```cpp
  YAML::Node node;
  node = settings;
```

The first line creates an empty node, the second is the assignment. The same `Settings` goes through at the assignment, `convert<Settings>::encode` takes over at that step, and the node that comes back is assigned to `node`. We split the two lines to get around that conversion in initialization.

The order of the two lines can't be reversed: when the second line runs, `node` has to exist already. That's the form we got in exchange for that compile error: between `Node` and a custom type, use assignment, not initialization with `=`.

The specialization's placement still has a requirement. `convert<Settings>` has to come after the definition of `Settings`, because `encode` reads three members and the specialization has to see the complete `Settings`. Reverse the order and the compiler reports that `Settings` is incomplete.

## Writing back to the file

The node is ready, and writing the file is the next line. main starts at line 41 and is 23 lines in total; here it is:

```cpp
int main(int argc, char* argv[]) {
  if (argc != 2) {
    std::cerr << "用法：greet <新问候语>\n";
    return 1;
  }

  Settings settings = YAML::LoadFile("greet.yaml").as<Settings>();
  settings.greeting = argv[1];

  YAML::Node node;
  node = settings;
  {
    std::ofstream fout("greet.out.yaml");
    fout << node; // 这里可以这样用，原因是，咱们的yaml-cpp已经重载好了文件IO流。
  }
  std::cout << "写回 greet.out.yaml，问候语是 " << settings.greeting << "\n";

  YAML::Emitter out;
  out << node;
  std::cout << "Emitter 再发一遍：\n" << out.c_str() << "\n";

  return 0;
}
```

main is a chain of steps. `LoadFile(...).as<Settings>()` reads the file into the struct, `settings.greeting = argv[1]` replaces the greeting, `node = settings` goes through `encode`, and finally the node is written to greet.out.yaml. Let's walk through the code.

There are two ways to write the file, and the example takes both. The first is `fout << node`: `std::ofstream` opens greet.out.yaml, yaml-cpp overloads `operator<<` for nodes, and the whole tree goes into the stream at once. The braces scope `fout` to one block; the file closes at the closing brace, and the content is written along with it.

The second is Emitter; that's the object we tried. `YAML::Emitter out;` creates an output stream, `out << node` sends the same tree out, and `out.c_str()` gets the string. The official How-To-Emit-YAML covers exactly this<RefLink :id="1" preview="yaml-cpp How-To-Emit-YAML wiki, Emitter as an output stream" />, and the code looks the same as writing directly to a file.

Which of the two to pick depends on where the result has to land. Writing to a file, the first saves you from creating an Emitter. If you need a string, or need to adjust formatting such as indentation, use Emitter. The example runs both, and the two outputs are identical character for character; we'll see the transcript below.

We run in the example directory with a new greeting as the argument:

```console
$ ./build/greet 早上好
写回 greet.out.yaml，问候语是 早上好
Emitter 再发一遍：
greeting: 早上好
repeat: 2
default_recipients:
  - 小明
  - 小红
  - 小刚

$ cat greet.out.yaml
greeting: 早上好
repeat: 2
default_recipients:
  - 小明
  - 小红
  - 小刚
$ head -1 greet.out.yaml   # 写回的文件第 1 行
greeting: 早上好

$ head -1 greet.yaml        # 原文件第 1 行，没有被改
# greet 的配置：问候语、重复次数、默认问候名单、输出开关
```

The transcript has three parts. The first is the program's own output; after the line about writing back greet.out.yaml, Emitter sends the whole tree again. The second is `cat greet.out.yaml`; the file has six lines. The third uses `head -1` to look at the first line of the written file and of the original. Let's compare these six lines.

Compare the six lines with the original file and the difference is clear. The original has 11 lines and the written file has 6; of the five missing lines, one is a comment, two are blank lines, and two are `output` and its `color`. Counting those five lines also lays out what writing back drops.

Comments are gone already when the file is read. `LoadFile` parses the bytes into a node tree; the hash lines are for human eyes and don't go into the tree. The tree has no comments, so writing it back naturally can't produce them. Line 1 of the written file is directly `greeting: 早上好`; the old `# greet 的配置：…` line survives only in greet.yaml, as we checked with `head -1`.

`output` is gone entirely. `Settings` has three members for three keys, and `encode` writes only those three; there is no `output` branch in the node at all. A key with no corresponding member in the struct we call an unmodeled key. This matters more than comments. Comments are layout: when they go you can see it at a glance at the written file. `output` is a configuration setting: the program runs fine without it, but the half that uses it can no longer read it.

This example has no code that reads `output`, so its disappearance isn't visible. In another program, `output.color` is the switch it needs; after writing back through the struct and reading it again, that setting is gone, and when we read it back we can't find where it went.

Blank lines are gone too, for the same reason. The written file is laid out according to the structure of the node; blank lines aren't part of the node, and the six lines sit together, so we don't see the old gaps in the `cat` output.

The original file wasn't touched at all. The program writes greet.out.yaml, a new file name, and `head -1 greet.yaml` still prints the comment line. To overwrite the original we'd have to change the output file name to greet.yaml, and keep a backup before changing it.

The difference between the two paths, side by side:

| Write-back path              | Unmodeled keys | Comments | Types                       |
| ---------------------------- | -------------- | -------- | --------------------------- |
| Edit the node and write      | kept           | lost     | fixed at the moment of assignment |
| Through `convert<Settings>`  | lost           | lost     | the members' declared types |

The first row of the table is the other path, where the code doesn't go through the struct. We wrote a few extra lines next to the example to try it: read the file into a node, change one key, and write it straight out with `fout << config`:

```cpp
YAML::Node config = YAML::LoadFile("greet.yaml");
config["greeting"] = "早上好";
std::ofstream fout("greet.out.yaml");
fout << config;
```

The file it writes looks like this; `output` is still there. Compare it with the six lines above:

```yaml
greeting: 早上好
repeat: 2
default_recipients:
  - 小明
  - 小红
  - 小刚
output:
  color: true
```

None of the eight lines is a hash line, so comments are lost just the same. On that point both paths agree: the node tree has no comments, and we won't find a hash line anywhere in the written file. The difference is unmodeled keys: the node-editing path doesn't change the shape of the tree, so `output` stays where it was. The struct path rebuilds a tree from `Settings`, and unmodeled keys have nowhere to live.

Each path preserves one thing. Editing the node preserves structure; going through the struct preserves types. That's the reasoning behind the two type cells: when editing the node, `config["greeting"] = "早上好"` assigns a string and the value is stored as a string, so the type is decided at the moment of assignment. Going through the struct, `greeting` is declared `std::string` and checked at compile time. Comments survive neither path; we tried both.

We can also have the program write a comment itself. With Emitter, put a `YAML::Comment("...")` next to the key to annotate, and one more hash line appears in the output. That's a newly written comment; the comments in the original file don't come back, because the node tree doesn't carry them.

::: warning Keep a backup before overwriting the original
The program writes back the whole file; once `fout` opens, the old content is gone. If you really do want to overwrite greet.yaml too, copy the original and keep it, or have the program write a temporary file and then rename it. The latter wasn't measured in this article; it's only a suggestion.
:::

## When a program should write the config

By this point, writing back is technically possible. What's left is judgment: we need to draw the line between what configuration the program should write and what it shouldn't.

A program's own state is a good candidate for the program to write. Who changed what, where the last run stopped, how big the window is, which directory was used last: users don't write these by hand, and their only reader is the program itself. Letting the program rewrite a whole file like this doesn't wipe out anyone's content; if it writes it wrong, rerun and the file is new again.

Configuration written by hand is a different matter. In a file like greet.yaml, comments are for people, blank lines separate groups of keys, and keys like `output` may not have made it into the struct yet. When the program rewrites the whole file, comments disappear, the layout flattens, and unmodeled keys vanish entirely. The transcript above is a complete demonstration of that; we just walked through it.

So the decision comes down to who owns the file. For a file the program owns, a full rewrite is fine. For a file the user owns, the program should only read it, or change only the keys it knows, and not overwrite the whole thing. Before writing back, we have to settle that ownership.

For user-owned files, we have a few paths:

1. Write only the files the program owns; read the user's configuration but never write it. Keep the two separate, each managing its own.
2. Add unmodeled keys to the struct too, with a few more lines in `encode`, and the rebuilt tree is complete. The cost is that the struct follows the shape of the configuration file: add a key to the file and the code changes with it.
3. Use the node-editing path: read it in, change one key, write it back, and unmodeled keys stay untouched. The cost is that types are checked at run time; write a wrong value and the compiler won't care.

All three paths have different costs. The last two both rewrite the user's file, and neither keeps comments. There's no version of writing back that comes free, so before choosing a path, ask what you need to preserve.

We should also look at who bears the cost. If a file the program owns is written badly, rerunning brings it back. When a user's handwritten file is wiped, what's lost is the comments and unmodeled keys they wrote, and the program running correctly can't bring them back. Factor that in before touching the file.

## Closing the loop: read, change, write back

Let's count what this article leaves behind. `convert<Settings>` gained `encode`, writing three members as three keys. `YAML::Node node; node = settings;` goes through `encode` on two lines; doing it in one doesn't compile. The file is written with `fout << node`, or sent out through Emitter, and the two outputs are the same.

The things lost are counted too. Comments are gone as soon as the file is read in, so they're gone when written back. Unmodeled keys have no place in `encode`, so they disappear entirely. The original file wasn't touched; to overwrite it you do it yourself, and make your own backup.

We've walked from `LoadFile` to `as<Settings>`, from `decode` to changing a member, and from `encode` to the file. Reading, changing, and writing back: the loop closes here. A program that can read its own configuration, change it, and save it back has both ends of the pipe connected. This is the last article in the configuration file topic; vol7 still has a logging topic later, which isn't the same thing as configuration.

## Accompanying example

The example is at `code/examples/vol7/practice-config/04-write-back/`: CMakeLists.txt, main.cpp, and greet.yaml. CMakeLists.txt is 15 lines and keeps one target, greet, still pulling yaml-cpp 0.9.0 from GitHub<RefLink :id="3" preview="yaml-cpp README, the official FetchContent setup" />. Two commands to build, typed in the example directory:

```console
$ cmake -B build -G Ninja
$ cmake --build build
```

The way to run it differs from the previous article, and the argument means something different. The previous one passed a recipient's name; this one passes a new greeting, as we see:

```console
$ ./build/greet 早上好
```

The program reads greet.yaml, replaces the greeting with 早上好, writes greet.out.yaml, then prints it once more through Emitter. To check the written file, `cat greet.out.yaml` shows all six lines at a glance, and `head -1 greet.yaml` looks at the original: line 1 is still the comment. One run finishes the check.

Run it again with a different argument and line 1 of greet.out.yaml follows, while `repeat` and the recipient list remain the values from greet.yaml.

## References

The external sources cited in the text are listed in the cards below, with numbers matching the citation markers in the text. The example source, build commands, and run transcript aren't in the cards; they come from the example directory in the repo and a local run, and their location is in the previous section.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="Jesse Beder"
    title="How-To-Emit-YAML (wiki)"
    publisher="GitHub Wiki"
    chapter="Emitter as an output stream, c_str to get the string"
    url="https://raw.githubusercontent.com/wiki/jbeder/yaml-cpp/How-To-Emit-YAML.md"
  />
  <ReferenceItem
    :id="2"
    author="Jesse Beder"
    title="yaml-cpp Tutorial (wiki)"
    publisher="GitHub Wiki"
    chapter="Converting To/From Native Data Types"
    url="https://raw.githubusercontent.com/wiki/jbeder/yaml-cpp/Tutorial.md"
  />
  <ReferenceItem
    :id="3"
    author="Jesse Beder"
    title="yaml-cpp README"
    publisher="GitHub"
    chapter="The official FetchContent setup"
    url="https://raw.githubusercontent.com/jbeder/yaml-cpp/master/README.md"
  />
</ReferenceCard>
