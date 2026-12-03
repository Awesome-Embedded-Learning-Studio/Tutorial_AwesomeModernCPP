---
title: "Advanced Techniques"
description: "The same small add/join library, run through four advanced spellings: matchers assert complex properties, generators run one set of assertions over many inputs, fixtures give each test case its own state, and BDD macros write a scenario a human can read. A measured run of 6 test cases and 10 assertions, the 6 entries ctest sees, and the repeated generator blocks inside -s are all in here"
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
reading_time_minutes: 22
prerequisites:
  - "vol7 ch04 02: Catch2 Basics"
  - "vol7 ch04 01: Choosing a Test Framework"
  - "vol7 ch02 02: FetchContent and CPM.cmake"
related:
  - "Catch2 Basics"
  - "Choosing a Test Framework"
  - "Modern CMake project structure: where directories go and how to split CMakeLists"
translation:
  source: documents/vol7-engineering/chapter04-testing/03-catch2-advanced.md
  source_hash: 325453fc7f0bee1904fdbe56b2b42606b685167f866c1f1876564c19175795cc
  translated_at: '2026-12-03T16:16:49+00:00'
  engine: deepseek-flash
  token_count: 5565
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# Advanced Techniques

The previous article, [Catch2 Basics][prev], walked through `TEST_CASE`, `REQUIRE`, `CHECK`, `SECTION`, and tags one by one, and floating-point comparison leaned on `Approx`. You can write test cases that way, and they read fine — good enough for the checks we do day to day.

The vehicle is still that small `add`/`join` library: `add` adds two integers, `join` glues two strings together. The examples live in `code/examples/vol7/testing/catch2-advanced/`, 6 test cases, and what we get after a run is `All tests passed (10 assertions in 6 test cases)`. The code in this article is pulled verbatim out of the examples, commands and output are recorded as they came out, and things that shift around like paths and seeds we'll cover at the end.

## The basic style is enough, until four situations force a different spelling

The trouble starts when the thing you assert on gets complicated. The `"helloworld"` that `join` produces — what we want to assert is "it starts with `hello`". Writing `s.substr(0, 5) == "hello"` passes too, but the word "starts" isn't in that assertion. We have to work out which piece `substr(0, 5)` cuts off before we know what it's checking. The property the assertion wants to state is buried inside the expression; it isn't written out.

Once the inputs multiply, the same set of assertions has to repeat. Run `1`, `2`, `3` each through it, copy the test case three times, change three constants, and the assertion body gets duplicated three times too. Want to add one line to that set of assertions, and all three places have to change.

When the setup code gets long and several test cases need to share one copy of it, `SECTION` starts to chafe too. What it shares is the setup at the top of the test case; the state variables are locals, and a different `TEST_CASE` can't reach them. We want the setup and a few helper functions in one place, and `SECTION` has nowhere to put them.

One more situation: the reader of the test case changes. The person reading it doesn't write C++, and what they want is a scenario like "give it two words, put them together, the result runs together". We can read that out of a `TEST_CASE` too, we just have to put the steps back together in our heads.

Each of the four situations has one matching spelling: matchers handle complex properties, generators handle input tables, fixtures handle setup that carries state, and BDD macros (behaviour-driven development) handle scenarios written for a human to read. All four go on the same `add`/`join`, and we'll walk them one at a time.

## Matchers: write out "what isn't satisfied"

Back to the trouble from the top. We want to assert that `"helloworld"` starts with `hello`, and we don't want to slice a piece off with `substr` to compare it. Take another road: let the property into the assertion's output. The examples have no ready-made failing case, so we write a separate little program `fail_matcher` with a single assertion in it, `s` is `"hello"`, and we require it to `StartsWith("world")`. It comes out like this (the wavy line above the banner is left out):

```terminal
$ ./build/fail_matcher
Randomness seeded to: 2610880304

fail_matcher is a Catch2 v3.16.1 host application.
Run with -? for options

-------------------------------------------------------------------------------
matcher failure shows values
-------------------------------------------------------------------------------
/tmp/catchadv/fail_matcher.cpp:6
...............................................................................

/tmp/catchadv/fail_matcher.cpp:8: FAILED:
  REQUIRE_THAT( s, Catch::Matchers::StartsWith("world") )
with expansion:
  "hello" starts with: "world"

===============================================================================
test cases: 1 | 1 failed
assertions: 1 | 1 failed
```

We read the `with expansion` line: on the left `"hello"` is the actual value, on the right `"world"` is the string it's required to start with, and `starts with` in the middle is the matcher's own description. One line writes the property, the actual value, and the requirement into the same sentence.

The same assertion as code is `REQUIRE_THAT(s, Catch::Matchers::StartsWith("world"))`. The manual is very direct about `REQUIRE_THAT`'s two arguments in this section, so let's check the exact wording:

> Matchers are most commonly used in tandem with the `REQUIRE_THAT` or `CHECK_THAT` macros. The `REQUIRE_THAT` macro takes two arguments, the first one is the input (object/value) to test, the second argument is the matcher itself.

The first argument is the value under test, the second is the matcher itself. A matcher is an object that can answer "does this value satisfy some property"; equality can be written as a matcher too, and complex properties are where it earns its keep. Scroll up one more line and the manual positions matchers:

> Matchers, as popularized by the Hamcrest framework are an alternative way to write assertions, useful for tests where you work with complex types or need to assert more complex properties.

Put the two sentences together: a matcher is another way to write assertions, useful where the thing under test is a complex type, or where the property you need to assert is complex. `==` compares two values directly; a matcher writes the property you want to check as an object, and once the property gets complicated, that reads clearer.

```cpp
TEST_CASE("string matchers", "[matchers]") {
    const std::string s = join("hello", "world");
    REQUIRE_THAT(s, Catch::Matchers::StartsWith("hello"));
    REQUIRE_THAT(s, Catch::Matchers::EndsWith("world"));
}

TEST_CASE("float matchers", "[matchers]") {
    REQUIRE_THAT(0.1 + 0.2, Catch::Matchers::WithinAbs(0.3, 1e-9));
}
```

Let's read the two test cases in the code. `join("hello", "world")` produces `"helloworld"`, `StartsWith("hello")` checks the beginning, `EndsWith("world")` checks the end, and each of the two `REQUIRE_THAT`s counts as one assertion. In the floating-point test case, `WithinAbs(0.3, 1e-9)` allows the difference between the actual value and `0.3` to be at most `1e-9`, also one `REQUIRE_THAT`.

Run it with `-s` and the output for the floating-point part is:

```text
-------------------------------------------------------------------------------
float matchers
-------------------------------------------------------------------------------
/tmp/catchadv/tests.cpp:16
...............................................................................

/tmp/catchadv/tests.cpp:17: PASSED:
  REQUIRE_THAT( 0.1 + 0.2, Catch::Matchers::WithinAbs(0.3, 1e-9) )
with expansion:
  0.30000000000000004 is within 0.000000001 of 0.29999999999999999
```

The expansion spells out both values. The left value is `0.30000000000000004`, what `0.1 + 0.2` computes to; the right value is `0.29999999999999999`, what `0.3` was stored as; the tolerance prints as `0.000000001`, that is `1e-9`. Work out the difference: it's on the order of `1e-17`, far below the tolerance. In the previous article we compared the two values with `==`, the difference sat in the lowest bit, and it didn't pass. Switch to a distance and the same addition passes.

The previous article's section on floating-point comparison widened the equality gate with `Approx`, and noted, as the docs do, that new code should switch to the floating-point matchers. `WithinAbs` here is that spelling, which is why the example's `tests.cpp` doesn't include `catch_approx.hpp`. You'll still run into `Approx` in old code; recognizing it is enough.

Flip through the example's `tests.cpp` and the `#include`s at the top each have a job: `catch_test_macros.hpp` brings `TEST_CASE`, `REQUIRE`, `CHECK`, and the rest of those macros; `catch_generators.hpp` gives `GENERATE`; `catch_matchers_string.hpp` brings `StartsWith` and `EndsWith`; `catch_matchers_floating_point.hpp` brings `WithinAbs`. The matcher factory functions all live under `Catch::Matchers`, and the example spells out the full name.

## Generators: one set of assertions over many inputs

The trouble we laid out at the start is still there: three copies of the test case, three constants changed, the assertion body repeated along with them. Change the spelling — put the input values into the test case and write the test body once:

```cpp
TEST_CASE("generator over values", "[generators]") {
    const int value = GENERATE(1, 2, 3);
    CHECK(add(value, 0) == value);
}
```

`GENERATE(1, 2, 3)` yields three values, and we write the test body once. When Catch2 runs this test case it takes one value per run, and the `CHECK` runs once each time, three runs in all. The manual calls this kind of spelling a data generator, also a data-driven or parametrized test case:

> Data generators (also known as _data driven/parametrized test cases_) let you reuse the same set of assertions across different input values.

Read it our way: the same set of assertions can be reused across different input values, with the generated values written right into the test case. Add `-s` and this test case shows up in the output as three blocks:

```text
-------------------------------------------------------------------------------
generator over values
-------------------------------------------------------------------------------
/tmp/catchadv/tests.cpp:20
...............................................................................

/tmp/catchadv/tests.cpp:22: PASSED:
  CHECK( add(value, 0) == value )
with expansion:
  1 == 1

-------------------------------------------------------------------------------
generator over values
-------------------------------------------------------------------------------
/tmp/catchadv/tests.cpp:20
...............................................................................

/tmp/catchadv/tests.cpp:22: PASSED:
  CHECK( add(value, 0) == value )
with expansion:
  2 == 2

-------------------------------------------------------------------------------
generator over values
-------------------------------------------------------------------------------
/tmp/catchadv/tests.cpp:20
...............................................................................

/tmp/catchadv/tests.cpp:22: PASSED:
  CHECK( add(value, 0) == value )
with expansion:
  3 == 3
```

The three blocks have the same name and line numbers — `tests.cpp:20` is the `TEST_CASE` line, `tests.cpp:22` is the `CHECK` line. The expansion value moves from `1 == 1` to `2 == 2` to `3 == 3`. Count it: one test case run three times, each run counting as one assertion, so this test case takes 3 of the total.

Generators also stack with `SECTION`; let's read the second generator test case in the example:

```cpp
TEST_CASE("generator with section", "[generators]") {
    const std::string left = GENERATE("a", "b");
    SECTION("joined length") {
        CHECK(join(left, "x").size() == left.size() + 1);
    }
}
```

Here there are two generated values, `"a"` and `"b"`, and we run the `SECTION` once for each of them, two partial runs total. A partial run is one execution of a test case that takes a single `SECTION` path. The manual has a line specifically about nesting generators and `SECTION`:

> In Catch2, this means that they respect the ordering and nesting of the `TEST_CASE` and `SECTION` macros, and their nested sections are run once per each value in a generator.

Read along with it: generators respect the order and nesting of `TEST_CASE` and `SECTION`, and nested sections run once per generated value. In `-s` the `joined length` block appears twice:

```text
-------------------------------------------------------------------------------
generator with section
  joined length
-------------------------------------------------------------------------------
/tmp/catchadv/tests.cpp:27
...............................................................................

/tmp/catchadv/tests.cpp:28: PASSED:
  CHECK( join(left, "x").size() == left.size() + 1 )
with expansion:
  2 == 2

-------------------------------------------------------------------------------
generator with section
  joined length
-------------------------------------------------------------------------------
/tmp/catchadv/tests.cpp:27
...............................................................................

/tmp/catchadv/tests.cpp:28: PASSED:
  CHECK( join(left, "x").size() == left.size() + 1 )
with expansion:
  2 == 2
```

Both blocks have identical titles, line numbers and expansion values, `2 == 2` both times. Count the length: `"a"` and `"b"` are both 1, and after gluing `x` on they're both 2, so the computed number is the same and the output is the same. Which block used which value, you can't tell from these two.

So generators have a cost: the input table moves into the test case, and the output doesn't necessarily carry which value is in play. When the generated value lands in the assertion it's fine, expansions like `1 == 1` and `2 == 2` map back to the input. When the assertion doesn't carry the value, as `joined length` doesn't, we have to find another way to make the current value visible when something goes wrong.

CTest isn't affected. A generator runs one test case three times but registers the same single test; `generator over values` appears only once in `ctest -N`. Count it: the assertion count grows with partial runs, the CTest entry count doesn't, the same as with `SECTION`.

## Fixtures: every test case gets its own state

`SECTION`'s sharing ends at the setup at the top of the test case; the state variables are still local. We want one stateful setup shared across several test cases, and we want to put helper functions in there too, and `SECTION` can't hold it. Catch2's tool for this situation is the fixture.

Let's look at the fixture in the example:

```cpp
struct Fixture {
    std::string text = "hello";
    void append(const std::string& extra) { text += extra; }
};

TEST_CASE_METHOD(Fixture, "fixture keeps state", "[fixture]") {
    append(" world");
    REQUIRE(text == "hello world");
}
```

`Fixture` has a member `text` initialised to `"hello"`, and a member function `append` that glues the incoming string onto `text`. `TEST_CASE_METHOD`'s first argument is the base class, followed by the test case name and tags, written the same as `TEST_CASE`. The difference is that the test case function becomes a member of the derived class, so inside the test case we can use `text` and `append` directly, without passing them in as arguments.

Let's look at what the manual says about `TEST_CASE_METHOD`:

> Creates a uniquely named class which inherits from the class specified by `className`. The test function will be a member of this derived class. An instance of the derived class will be created for every partial run of the test case.

Read it this way: it creates a uniquely named class inheriting from the specified `className`, and the test function is a member function of that derived class. For every partial run of the test case, one instance of the derived class gets created, and state travels with the instance.

::: warning When you write class, remember to put members in public
The example's `Fixture` uses `struct`, so members are public by default. Change it to `class` and `text` and `append` default to private, the derived class `TEST_CASE_METHOD` generates can't reach them, and compilation stops on the `append(" world")` line, reporting `is private within this context`. If you really want `class`, write them under `public:`.
:::

Let's run it with us: after `append(" world")`, `text` is `"hello world"`, and that's what `REQUIRE` checks. In `-s` this block is `tests.cpp:39: PASSED:`, expansion `"hello world" == "hello world"`, one assertion.

The difference from `SECTION` is in how it's organized. `SECTION` leaves the setup at the top of the test case, each branch reruns from there, and state is a local variable. A fixture packs state and methods into a class, the test case function becomes a member function, and every partial run gets a fresh instance. Compare the two: the isolation works the same; where the setup goes, and whether you can carry methods along, is the difference.

When the setup is simple and only one test case uses it, `SECTION` is enough. When it's complex, needs member functions, and several test cases share the same set, a fixture suits us better.

## BDD: write the test case as a scenario for a human to read

Sometimes a test case isn't just for the people writing the code. Product, test, and docs colleagues need to read it too, and they don't read C++. What they want is a scenario: given what condition, do what, what's the result. Catch2's BDD macros give this situation a spelling. The manual has two sentences; let's put them side by side:

> In addition to Catch's take on the classic style of test cases, Catch supports an alternative syntax that allow tests to be written as "executable specifications" (one of the early goals of Behaviour Driven Development).
>
> This macro maps onto `TEST_CASE` and works in the same way, except that the test case name will be prefixed by "Scenario: "

Read the two together. The first says that besides the classic style of test cases, Catch also supports writing tests as executable specifications, which was one of BDD's early goals. `This macro` in the second refers to `SCENARIO`: `SCENARIO` maps onto `TEST_CASE` and works the same way, except that the test case name gets a `Scenario:` prefix.

```cpp
SCENARIO("join builds a sentence") {
    GIVEN("two words") {
        std::string a = "hello";
        std::string b = "world";
        WHEN("they are joined") {
            std::string s = join(a, b);
            THEN("the result is concatenated") {
                REQUIRE(s == "helloworld");
            }
        }
    }
}
```

Look at these lines: `SCENARIO` names the scenario, `GIVEN` states the condition, `WHEN` states the action, `THEN` states the result. `GIVEN`, `WHEN`, and `THEN` all map onto `SECTION` in Catch2, and at run time they follow section nesting. In the example `GIVEN` holds two words, `WHEN` calls `join` once, and `THEN` checks the glued result.

Run `--list-tests` and this entry is `Scenario: join builds a sentence`, the name carrying the prefix, with no tag line under it — the example didn't put tags on the `SCENARIO`. Of the 6 test cases, every other one is followed by a tag line; only this one isn't:

```text
All available test cases:
  string matchers
      [matchers]
  Scenario: join builds a sentence
  fixture keeps state
      [fixture]
  generator with section
      [generators]
  generator over values
      [generators]
  float matchers
      [matchers]
6 test cases
```

CTest registers the same name, prefix and all. Run `ctest -N` and the listing comes out like this:

```text
Test project /tmp/catchadv/build
  Test #1: Scenario: join builds a sentence
  Test #2: fixture keeps state
  Test #3: float matchers
  Test #4: generator over values
  Test #5: generator with section
  Test #6: string matchers

Total Tests: 6
```

Count it: 6 tests, and `Scenario: join builds a sentence` is one of them, the name matching what `--list-tests` showed. The CTest entry count hasn't changed, which we already said back in the generator section.

Add `-s` and this block's header prints all three section levels together:

```text
-------------------------------------------------------------------------------
Scenario: join builds a sentence
      Given: two words
       When: they are joined
       Then: the result is concatenated
-------------------------------------------------------------------------------
/tmp/catchadv/tests.cpp:48
...............................................................................

/tmp/catchadv/tests.cpp:49: PASSED:
  REQUIRE( s == "helloworld" )
with expansion:
  "helloworld" == "helloworld"
```

The three section names sit indented under `Scenario: join builds a sentence`. Three levels of nesting, only one path, so count the assertions: this test case runs once, one assertion. The run mechanics are still `TEST_CASE` plus `SECTION`.

When is it worth using? Go by the reader: if there are people in there who don't write code, and the scenario names save them a translation, it's worth it. For a test case meant purely for people who write code, `TEST_CASE` is less trouble, no need to wrap three levels of section; BDD is just a choice of spelling.

## All four together: how the assertion count adds up

We run all 6 test cases and the end is this line:

```terminal
$ ./build/tests
Randomness seeded to: 1991350815
===============================================================================
All tests passed (10 assertions in 6 test cases)
```

10 assertions, 6 test cases. Let's check that count:

| Test case | Assertions | Where they come from |
| --- | --- | --- |
| `string matchers` | 2 | two `REQUIRE_THAT`s |
| `float matchers` | 1 | one `REQUIRE_THAT` |
| `generator over values` | 3 | three generated values, one run each |
| `generator with section` | 2 | two generated values, one `SECTION` run each |
| `fixture keeps state` | 1 | one `REQUIRE` |
| `Scenario: join builds a sentence` | 1 | three levels of section, one path |
| Total | 10 | 6 test cases |

2 plus 1 plus 3 plus 2 plus 1 plus 1 comes to exactly 10 when we count it. The run summary is `100% tests passed out of 6`, `Total Test time (real) = 0.02 sec`.

Put the four side by side. `ctest -N` still lists 6, one per test case. Generators run a test case three times, fixtures build one instance per partial run, BDD is still `TEST_CASE`. Count it: the only thing that changes is the assertion count.

Count the repeated blocks in `-s` — one block per partial run: `generator over values` three blocks, `generator with section` two, and `Scenario`'s three levels of section merge into one block. If a block fails, the title and line number point at the location in the code, and the expansion gives the number computed at the time.

Look back at `vector sizing` from the previous article: one test case run twice, contributing 5 assertions, counted the same way.

## When to use which

Four situations and four spellings; we pick by the job in hand:

- The thing you assert on is a complex type, or what you need to check is a property — use a matcher. `REQUIRE_THAT` plus a ready-made matcher, and the failure output states which property wasn't satisfied.
- The same set of assertions has to run over an input table — use a generator. The input values go straight into the test case, the body is written once, and how many runs happen is decided by the values in the table.
- The setup carries state, needs member functions, or several test cases share one set of setup — use a fixture.
- The test case has to be readable by people who don't write code — use the `SCENARIO` style.

The four stack, and the example stacks a generator with `SECTION` in one place. Before stacking, ask what that spelling saves: for string equality, `REQUIRE(s == "expected")` is shorter than `REQUIRE_THAT(s, Catch::Matchers::Equals("expected"))` and reads better. `Equals` is a ready-made string matcher. A setup used only once, written as a fixture, is an extra layer of class.

Writing custom matchers, the generator interface, type-parametrized test cases, template fixtures — all of that lives in deeper docs; this article only walks the basic use of the four.

## About reproducible output

The execution order of test cases changes every run; the `Randomness seeded to: 1991350815` line at the top is this run's seed, and it changes with every run. The order of `--list-tests` and the order of blocks in `-s` float with the seed, so it's normal if yours comes out laid out differently from what's here. As the previous article said, Catch2 has used a random order by default since 3.9.0.

What doesn't change is these numbers: 6 test cases, 10 assertions, three runs for the generator, two for `generator with section`, 6 entries in `ctest -N`, `100% tests passed out of 6`. They follow `tests.cpp`, not the seed, so several runs give us the same result.

The paths are from that moment too. `/tmp/catchadv/tests.cpp` is where the source sat at the time, `/tmp/catchadv/build` is the build tree, and yours is your own directory. Line numbers come from the source: `tests.cpp:20` is the `TEST_CASE` line of `generator over values`, `tests.cpp:22` is the `CHECK` line, and as long as the source doesn't move they don't.

`Total Test time (real) = 0.02 sec` follows the machine and the load; don't take it as a performance number. The failure output earlier only leaves out the wavy line above the banner; the test case name, the assertion text, the expansion value and the summary lines are all recorded as they came out. The three `-s` excerpts in the generator section leave no line out.

## The accompanying example

The examples are in `code/examples/vol7/testing/catch2-advanced/`, five files. `calc.h` declares `add` and `join`, and `calc.cpp` has one `return a + b` each. Flip through `tests.cpp` and it's the 6 test cases this article quotes verbatim, with matchers, generators, fixtures and BDD each taking one block or several. `CMakeLists.txt` pulls Catch2 v3.16.1 with FetchContent, builds `tests`, links `Catch2::Catch2WithMain`, and ends with `catch_discover_tests`. `README.md` has the build commands and five things worth looking at, and those line up with the behaviours in this article.

Three commands from the README:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

To see what a matcher failure looks like, the example directory doesn't have that failing test case. Write a separate small file, `s` is `"hello"`, assert it `StartsWith("world")`, build it and run it directly, not through ctest, and the screen shows the `"hello" starts with: "world"` from earlier.

## References

The sentences we quoted all come from the pages below; the links point at the Catch2 repository's devel branch docs.

- [Catch2's matcher docs][catch2-matchers] — the two arguments of `REQUIRE_THAT`, and the sentences on complex types and complex properties, come from here.
- [Catch2's generator docs][catch2-generators] — the sentences about running one set of assertions over many inputs and about nested sections running once per generated value are here.
- [Catch2's fixture docs][catch2-fixtures] — the explanation of `TEST_CASE_METHOD` comes from here.
- [Catch2's test cases and SECTION docs][catch2-test-cases] — the `SCENARIO` prefix and mapping come from the BDD part here.
- [Catch2 repository][catch2-repo] — v3.16.1, the version the example pins, is here.

[prev]: 02-catch2-basics.md
[catch2-matchers]: https://github.com/catchorg/Catch2/blob/devel/docs/matchers.md
[catch2-generators]: https://github.com/catchorg/Catch2/blob/devel/docs/generators.md
[catch2-fixtures]: https://github.com/catchorg/Catch2/blob/devel/docs/test-fixtures.md
[catch2-test-cases]: https://github.com/catchorg/Catch2/blob/devel/docs/test-cases-and-sections.md#bdd-style-test-cases
[catch2-repo]: https://github.com/catchorg/Catch2
