---
title: "Matching your own struct"
description: "Gather the value extraction scattered around main into Settings: member defaults, a convert<Settings> specialization, six recorded runs of different inputs, and what the bad-type and missing-key exception messages can each pinpoint"
chapter: 7
order: 3
tags:
  - host
  - cpp-modern
  - intermediate
  - 进阶
difficulty: intermediate
platform: host
cpp_standard: [20]
reading_time_minutes: 18
prerequisites:
  - "vol7 practical topic 02: Reading it in: reading configuration with yaml-cpp"
related:
  - "Reading it in: reading configuration with yaml-cpp"
  - "Writing it back"
  - "What belongs in a config file"
translation:
  source: documents/vol7-engineering/practical01-bootstrap-with-config-file/03-struct-mapping.md
  source_hash: a0e3de4baba93ffc18327089de3b8ab15d3cbb789cb850684addc982b1d94d52
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 6483
---

# Matching your own struct

## Values scattered through main, and the file keeps growing

The previous article, [Reading it in: reading configuration with yaml-cpp](02-read-config-with-yaml-cpp.md), loaded greet.yaml into a tree of nodes, and a few more lines of value extraction landed in main.cpp. Let's pull that part out on its own, lines 13 through 24:

```cpp
  YAML::Node config = YAML::LoadFile("greet.yaml");
  const std::string greeting = config["greeting"].as<std::string>();
  const int repeat = config["repeat"].as<int>();

  for (int i = 0; i < repeat; ++i) {
    std::cout << greeting << "，" << name << "！\n";
  }

  for (YAML::const_iterator it = config["default_recipients"].begin();
       it != config["default_recipients"].end(); ++it) {
    std::cout << greeting << "，" << it->as<std::string>() << "！\n";
  }
```

Let's count the key names. `greeting` is written once, `repeat` is written once, and `default_recipients` is written once on each of the `begin()` and `end()` lines. Three values, four key names, and `greeting` and `repeat` each have to take a variable name as well. If the program is going to print, none of these names can be avoided on any line.

Key names scattered through the program are also a nuisance to change. Rename `default_recipients` in greet.yaml, and the `begin()` and `end()` lines in main.cpp have to change together. Both are string literals, so miss one and compilation still passes. Leave both unchanged and the recipient list is silently skipped at runtime. Change only one and the loop's start and end no longer agree, and the program crashes or loops forever.

Let's try adding a few more values. `output.color` needs a bool, a timeout needs an int, a log level needs a string, and each one is written from the same mold: `config["key"].as<Type>()`. The first half of main is all extraction, and the printing logic gets pushed to the end; someone reading the code has to get past a long run of square brackets before seeing what the program actually does.

`config["repeat"]` gets a node; `as<int>()` is what pulls an int out of that node. The node itself doesn't know what type it is supposed to become; the type is ours to name in the angle brackets of `as`, and a wrong type throws at this step.

The key name is written in the YAML file and again in the extraction statement, and the two have to line up. Add another configuration item and the extractions in main grow line by line; every line we add is one more name that has to line up.

There are no defaults either. We want `repeat` to run once when it isn't written, and there's nowhere in the current code to say that. `config["repeat"].as<int>()` only extracts; if the key isn't there, it throws. Which value a missing key should fall back to is something only the program knows, yet not a line in it expresses that.

There's no validation either. Put 99 for `repeat` and the program dutifully prints 99 times. Put a pair of empty quotes for `greeting` and what prints is a run of punctuation with nothing in it. "1 to 10", "must not be empty": requirements like these belong to the greet program itself, and at the YAML layer nobody is watching them.

The error messages are hard to read, too. The exception is thrown inside `as`, main doesn't catch it, the program simply aborts, and a terminate line hangs in front of the message. A missing `greeting` gives an `invalid node`; a missing `repeat` gives a bare `bad conversion`; only a malformed value comes with a line and column. Which key it is and what it should contain is left for us to work out against greet.yaml. Misspell a key name by one letter and the program only fails when execution reaches that line; the compiler can't see it.

This article gathers those scattered extractions into one type. We'll define `Settings`, give its members defaults, and write a `convert` specialization so that `LoadFile(...).as<Settings>()` gets the filled-in struct in one step. Extraction, defaults, validation, and error reporting each get the place they belong.

## Define a struct to hold the values

Let's put the things to hold on the table. In main.cpp we define a `Settings` whose members match the three keys we use in greet.yaml; the `output` key is not picked up in this article:

```cpp
struct Settings {
  std::string greeting;
  int repeat = 1;
  std::vector<std::string> recipients;
};
```

Three members are laid out here; let's take them one by one. `greeting` and `repeat` have the same names as the keys, while `recipients` maps to `default_recipients`, whose key name is a little long, so the member name is shortened. That mapping is written in `decode`; it's the lookup table of the `convert` specialization, not a requirement YAML imposes. `decode` is what reads the node into the struct, and the section on the `convert` specialization below pastes its full text. `greeting` is a string, `repeat` is an integer, and `recipients` holds a list. Initial values can be given right at the declaration: `repeat` is followed by `= 1`. `greeting` and `recipients` have none written, so default construction gives an empty string and an empty vector.

We use struct, whose members are public by default, so main can read `settings.greeting` directly. There's no need to hide the members here; struct is enough.

We use `std::vector<std::string>` for the list rather than a fixed-length array. How many entries the list has isn't known at compile time; whether the person writing greet.yaml wants three names or five is theirs to decide, and the vector holds however many are written.

We don't give `recipients` a default value, and it doesn't need one. If the list isn't in the file, `decode` doesn't touch it, `Settings` constructs empty, and the print loop doesn't run even once.

The 1 for `repeat` appears in two places: the member initializer and the `decode` code that gives 1 when the key is absent. Let's lay both out: `decode` assigns `repeat` every time, so what actually takes effect is that code. The member initializer only applies when a `Settings` is constructed on its own; the path through `as<Settings>()` never reaches it. Writing the same number in both places lets a reader see at a glance that a missing key falls back to 1.

The form in `decode` that asks whether the key exists and gives 1 when it doesn't is a ternary (`condition ? value1 : value2`, written on one line), and it has an alternative. yaml-cpp's `as` takes a default value and returns it when the key is absent; in a probe we tried `c["missing"].as<int>(42)`, which returned 42. How this overload behaves when the key is present but the type is broken we didn't test, so this article doesn't recommend it. The example still uses the ternary, with the 1 sitting right in the assignment statement for anyone to read. The accompanying example is at `code/examples/vol7/practice-config/03-config-to-struct/`; its main snippet is pasted later.

Let's put the two forms side by side:

| Form                            | Key absent        | Key present, value has the wrong type | Source                                      |
| ------------------------------- | ----------------- | ------------------------------------- | ------------------------------------------- |
| Member initializer + `decode` ternary | The 1 from the ternary | Throws `bad conversion`, with line and column | The example, and groups two and five of the six runs below |
| `node["repeat"].as<int>(1)`     | Returns 1         | Not tested                            | Local probe                                 |

We need to keep the struct and the rules separate. The struct holds the values that were read; `greeting` must not be empty and `repeat` must be between 1 and 10, and both are requirements of the greet program itself, unrelated to the shape of the YAML file. The example puts the two checks after `decode` and before printing:

```cpp
    Settings settings = YAML::LoadFile("greet.yaml").as<Settings>();
    if (settings.greeting.empty()) {
      std::cerr << "greeting 不能为空\n";
      return 1;
    }
    if (settings.repeat < 1 || settings.repeat > 10) {
      std::cerr << "repeat 要在 1 到 10 之间\n";
      return 1;
    }
```

In the example's main we can see the file load and the two checks wrapped in a `try`. The `catch` catches `YAML::Exception` and prints `e.what()` verbatim, prefixed with "读配置失败：". The two messages that come from yaml-cpp are exactly what comes out of `e.what()`.

The range 1 to 10 is set by the greet program itself, with nothing to do with YAML. A different program might use 1 to 100, or no upper bound at all.

Why not check inside `decode` as well? `decode` answers whether this node can become a `Settings`. If the shape is wrong, it returns false and `as` throws `bad conversion`, and there's nowhere in that message to put greet's own words. Whether a value is usable is another matter; with the check in the main program, the message is ours to write and can say which requirement failed. Use the same `Settings` in another program and the rules may differ; `decode` can't settle those either.

::: tip A default is not validation
When a key is missing, `decode` fills in a 1; that's supplying a value on the file's behalf. When the value is there but it's 99, `decode` accepts it just the same, and catching the out-of-range value is up to the main program. Keep the two things separate: the default handles the case where nothing was written, and validation handles the case where something was written but doesn't meet the requirements.
:::

## Write a convert specialization so as knows Settings

There's no ready-made conversion between `Settings` and `YAML::Node`. To make `as<Settings>()` work, we have to tell yaml-cpp how to read a node into `Settings`. The Tutorial wiki gives one route, in these words<RefLink :id="1" preview="yaml-cpp Tutorial wiki, Converting To/From Native Data Types" />:

> To use yaml-cpp with your own data types, you need to specialize the `YAML::convert<>` template class.

In our own words: to hand yaml-cpp a type of your own, you specialize the `YAML::convert<>` template class. The wiki uses `Vec3` as its example, a struct plus a specialization; the original is pasted verbatim below:

```cpp
struct Vec3 { double x, y, z; /* etc - make sure you have overloaded operator== */ };
```

```cpp
namespace YAML {
template<>
struct convert<Vec3> {
  static Node encode(const Vec3& rhs) {
    Node node;
    node.push_back(rhs.x);
    node.push_back(rhs.y);
    node.push_back(rhs.z);
    return node;
  }

  static bool decode(const Node& node, Vec3& rhs) {
    if(!node.IsSequence() || node.size() != 3) {
      return false;
    }

    rhs.x = node[0].as<double>();
    rhs.y = node[1].as<double>();
    rhs.z = node[2].as<double>();
    return true;
  }
};
}
```

The shape of the specialization isn't complicated; let's go through it. It's written inside `namespace YAML`, where `template<>` marks it as a specialization for one concrete type, and the `Vec3` in `convert<Vec3>` is the type it serves. There are two static members: `encode` turns a `Vec3` into a `Node`, and `decode` reads a `Node` into a `Vec3`. The signature of `decode` is `static bool decode(const Node& node, Vec3& rhs)`; it returns bool, and false means this node doesn't look like a `Vec3`.

Both functions are static, meaning they hang off the type rather than an object. They don't read or write any state belonging to a `convert` object, so calling them doesn't require constructing one.

We could also bypass the specialization and write our own function that reads a `Settings` from a node. Callers would have to remember to use it, and the `as<Settings>()` form would be out. A specialization plugs into yaml-cpp's own conversion interface, so anyone elsewhere writing `as<Settings>()` doesn't need to know what we wrote.

Back to the shape of `Vec3`: in YAML it's a sequence with three doubles in order, which is why `decode` checks `IsSequence()` and `size() == 3`. The shape of `Settings` is a mapping, so the check becomes `IsMap()` and extraction goes by name. The first article, [What belongs in a config file](01-what-belongs-in-config.md), borrowed three basic building blocks from chapter 1 of the YAML spec — mappings, sequences, scalars<RefLink :id="2" preview="YAML 1.2.2 spec, chapter 1 Introduction to YAML" /> — and in code they're three predicates, which the previous article went through one by one; the one used in `convert` is `IsMap()`. The example's `convert<Settings>` in full:

```cpp
namespace YAML {
template <>
struct convert<Settings> {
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

`LoadFile("greet.yaml")` returns the root node of the whole file, as we saw in the previous article. `as<Settings>()` passes that root node to `convert<Settings>::decode`. greet.yaml's top level is a mapping, so `IsMap()` passes. Write the file's top level as a sequence someday and `decode` returns false on its first line.

We fed a sequence to `as<Settings>()` in a probe. The node fails `IsMap()`, `decode` returns false, `as` throws, and the message is `yaml-cpp: error at line 1, column 1: bad conversion`. The line and column point at the node itself: the sequence starts at line 1, column 1. It doesn't say which line is wrong, only that the shape of the whole thing is wrong.

The `greeting` line has no empty check, as we can all see. `greeting` is required, so if it's missing we let the exception propagate and main's `catch` pick it up. What the missing-key message looks like will be visible after the sixth run.

Turning to the `repeat` line: it asks whether `node["repeat"]` exists, takes it as an int if so, and gives 1 if not. The wiki says looking up a key doesn't quietly add it<RefLink :id="1" preview="yaml-cpp Tutorial wiki, Basic Parsing and Node Editing" />, so this probe doesn't modify the node and doesn't add a `repeat` to greet.yaml. Ask and then extract, and what you get is the value written in the file. If it isn't in the file, the second half of the ternary takes over.

The list block uses an `if` initializer; let's read it in steps. `const Node& list = node["default_recipients"]` binds the list to a reference, `list && list.IsSequence()` confirms it exists and is a sequence, and then the loop walks indices from 0 to `size() - 1`, collecting each entry as a string into `recipients`. If the list is missing, or written as a scalar, `recipients` stays empty and the program runs as before, just without printing the list lines.

At the end we see `return true`, which tells `as` the conversion succeeded.

Let's confirm: `convert` only implements the `decode` half. The original `Vec3` example writes both directions, with `encode` turning the object back into a node. `Settings` here only covers reading in; writing back is the next article's job. `as<Settings>()` works fine without `encode`, since it only uses `decode`. `encode` only comes into play when we want to store a `Settings` back into a file.

::: warning The specialization has to go in the right place
We write the `convert` specialization inside `namespace YAML`, and the definition of `Settings` has to come before the specialization. The specialization needs to see a complete `Settings` to write members like `rhs.greeting`; reverse the order and the compiler reports that `Settings` is undeclared or incomplete.
:::

## Run all six inputs

The greet.yaml in the example directory is the same file the first article, What belongs in a config file, and the second, Reading it in, use, unchanged word for word; main.cpp has switched its extractions to `as<Settings>()`. We change greet.yaml into five other states, run six groups including the unmodified one, use the same command every time, and paste the output verbatim below; the change for each group is in the comment after the command:

```console
$ ./build/greet Alice          # 正常配置（repeat 2）
你好，Alice！
你好，Alice！
你好，小明！
你好，小红！
你好，小刚！

$ ./build/greet Alice          # 删掉 repeat，名单只留两个人，走默认值
你好，Alice！
你好，小明！
你好，小红！

$ ./build/greet Alice          # repeat 改成 99，范围校验
repeat 要在 1 到 10 之间

$ ./build/greet Alice          # greeting 改成空串，必填校验
greeting 不能为空

$ ./build/greet Alice          # repeat 改成“两次”（完整文件，repeat 在第 3 行），类型错误
读配置失败：yaml-cpp: error at line 3, column 9: bad conversion

$ ./build/greet Alice          # 删掉 greeting，缺必填键
读配置失败：invalid node; first invalid key: "greeting"
```

Group one, run as is. `repeat` is 2, so Alice prints twice, and the three people in the list print once each, five lines. The output matches what the previous article's main printed: extraction moved into a struct, and the output didn't change.

Group two deletes the whole `repeat` line and cuts the list to two people. No exception; Alice prints once, `repeat` falls back to 1, and the 1 in this group comes from the ternary in `decode`. The list has only two people left, so two lines follow.

Comparing groups one and two, the output differs in two places: both `repeat` and the number of list entries changed. Someone editing the config who sees the line count change can look back at those two items in greet.yaml and understand.

Groups three and four change values: `repeat` to 99, `greeting` to an empty string. Neither group reaches a yaml-cpp exception; the messages come from the two checks in main. This is what keeping business validation after `decode` looks like: the program writes the message itself and says which requirement failed.

Group five replaces the value of `repeat` in the full greet.yaml with "两次" (line 1 is a comment, line 2 is greeting, repeat is on line 3). The type doesn't match, `as<int>()` throws, and main's `catch` prints a line saying the config failed to load, followed by `yaml-cpp: error at line 3, column 9: bad conversion`. Line 3 is the `repeat` line, and column 9 is where the value starts: `repeat` is six letters, then a colon and a space, and the value begins at column 9. With line and column given that precisely, we don't have to count lines ourselves.

Group six deletes the whole `greeting` line. `greeting` has no default in `decode`, `node["greeting"].as<std::string>()` can't extract anything, the exception propagates, and the message is `invalid node; first invalid key: "greeting"`. This one comes without a line and column; it comes with the key name. The program writes `node["greeting"]`, `greeting` appears verbatim in the message, and it's obvious at a glance which item is missing.

Let's put the difference between the two messages side by side. The bad-type message points to a line and column in the file, because there's a concrete value to point at. The missing-key message gives a key name; the key isn't in the file at all, so there's no value to point to. One answers where something is wrong, the other answers what's missing.

Running the six groups covers the kinds of mistakes people commonly make in config files. A value written wrongly, a missing key, an out-of-range value, a required item left empty — each has its own destination. Here's a small table showing which layer catches each group:

| Input change                             | Caught by                         | Message printed                    |
| ---------------------------------------- | --------------------------------- | ---------------------------------- |
| As is                                    | Nothing catches it                | Five greeting lines                |
| Delete `repeat`, list cut to two         | The ternary in `decode` supplies 1 | One greeting line plus two list lines |
| `repeat` set to 99                       | Range check in main               | `repeat 要在 1 到 10 之间`          |
| `greeting` set to an empty string        | Emptiness check in main           | `greeting 不能为空`                 |
| `repeat` set to "两次"                   | yaml-cpp's type conversion        | `bad conversion`, with line and column |
| Delete `greeting`                        | The extraction in `decode`        | `invalid node`, with the key name  |

## After gathering it into one type

Let's look back and count what this article leaves behind. `Settings` has three members catching the three keys used in greet.yaml; the `output` key isn't touched. `repeat`'s default is written in the member initializer and in `decode`, and when going through `as<Settings>()`, the ternary is what takes effect. `convert<Settings>` makes `as<Settings>()` work; `decode` checks `IsMap()`, returns false if the node isn't a mapping, and `as` throws `bad conversion`. Business validation stays in main, with messages written by the program itself. We ran six input groups, and the normal case, missing key, out-of-range value, empty string, bad type, and missing required item each land on a row of the table above.

To hook a struct into your own project, the route is much the same. Name the members after the config keys; long names can be shortened (the example's `recipients` maps to `default_recipients`), and the mapping goes in `decode`. In `decode`, check the node's shape, extract the required items, fill in defaults for anything not written, and collect the list into a vector. Keep business rules in the main program; don't stuff them into `decode`.

Moving on: the next article, Writing it back, goes the other direction and turns `Settings` back into a YAML file. The `encode` half gets filled in then; the file written back has to match greet.yaml, and how to handle comments and key order is that article's subject.

Let's also mention what this article doesn't touch. `encode` and writing the file back are left for the next article. We don't cover the exception class hierarchy, only the two messages that show up in the example. The details of the YAML spec were covered in the first article and aren't repeated here.

## The accompanying example

We put three files under `code/examples/vol7/practice-config/03-config-to-struct/`: CMakeLists.txt, main.cpp, and greet.yaml. The last, greet.yaml, is the same file the first article, What belongs in a config file, and the second, Reading it in, use, unchanged word for word. CMakeLists.txt follows the previous article's setup and pulls yaml-cpp 0.9.0 from GitHub<RefLink :id="3" preview="yaml-cpp README, the official FetchContent setup" />, keeping only the greet target. Building is still two commands:

```console
$ cmake -B build -G Ninja
$ cmake --build build
```

Once built, run it inside the example directory with a name: `./build/greet Alice`. The six input groups need no code changes: edit greet.yaml and run the same command again. Go in the order of the six groups above: group one as is; group two deletes `repeat` and cuts the list to two people; group three sets `repeat` to 99; group four sets `greeting` to an empty string; group five sets `repeat` to "两次" in the full file (it's on line 3); group six deletes `greeting`. After each group, restore the file before running the next.

After editing greet.yaml, run it directly; no reconfigure and no recompile needed.

::: warning Relative paths are resolved from the working directory
`"greet.yaml"` has no directory component, so the program looks for it relative to the working directory. We run it in the example directory, where the file sits right beside it. Run from another directory and you have to bring greet.yaml along or change the path to an absolute one.
:::

## References

The external sources cited in the text are listed in the card below, with numbers matching the citation markers in the text. The example source, build commands, and six recorded runs aren't in the card; they come from the repository's example directory and local test runs, and their location is given in the previous section.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="Jesse Beder"
    title="yaml-cpp Tutorial (wiki)"
    publisher="GitHub Wiki"
    chapter="Basic Parsing and Node Editing, Converting To/From Native Data Types"
    url="https://raw.githubusercontent.com/wiki/jbeder/yaml-cpp/Tutorial.md"
  />
  <ReferenceItem
    :id="2"
    author="YAML Language Development Team"
    title="YAML Ain't Markup Language (YAML™) Specification, Revision 1.2.2"
    publisher="yaml.org"
    :year="2021"
    chapter="Chapter 1, Introduction to YAML"
    url="https://yaml.org/spec/1.2.2/"
  />
  <ReferenceItem
    :id="3"
    author="Jesse Beder"
    title="yaml-cpp README"
    publisher="GitHub"
    chapter="the official FetchContent setup"
    url="https://raw.githubusercontent.com/jbeder/yaml-cpp/master/README.md"
  />
</ReferenceCard>
