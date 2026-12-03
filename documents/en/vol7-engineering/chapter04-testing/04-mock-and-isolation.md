---
title: "Mock and Test Isolation"
description: "Report's constructor takes a Clock interface, and the same code under test gets two suites: a gMock mock with pre-programmed expectations, and a hand-written fake under Catch2. How to write MOCK_METHOD and EXPECT_CALL, what gMock prints when an expectation goes unmet, how to choose between mock and fake, and every output here comes from a real run"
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
  - "vol7 ch04 03: Advanced Techniques"
  - "vol7 ch04 02: Catch2 Basics"
  - "vol7 ch02 02: FetchContent and CPM.cmake"
related:
  - "Advanced Techniques"
  - "Catch2 Basics"
  - "Modern CMake project structure: where directories go and how to split CMakeLists"
translation:
  source: documents/vol7-engineering/chapter04-testing/04-mock-and-isolation.md
  source_hash: 44d6448b0238129d61d3567ce4d109f6981d7db278a20f96723c024b51dcee18
  translated_at: '2026-12-03T16:17:36Z'
  engine: deepseek-flash
  token_count: 8540
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
---

# Mock and Test Isolation

The previous article, [Advanced Techniques][prev], walked through matchers, generators, fixtures, and BDD one at a time, and `add` and `join` were still pure functions: fix the inputs and the output is fixed, so you can write the test however you like. Real classes don't always cooperate like that. The object we set up in this article is called `Report`, and it has a `stamp()` that glues the current time into a string. Where that time comes from turns into a question the test can't dodge.

Call the system clock directly and the result changes on every run, so any expected value hard-coded in the assertion is wasted. We want `stamp()` tested as if it were frozen at a particular instant, and the system clock doesn't take orders.

To write assertions on `stamp()` we can't very well write in every possible instant. Hard-code one instant and the test is only right at that moment; loosen it to checking just the `"at "` prefix and the check is too slack to catch anything. Neither end feels good, and the reason is that the code under test reads the clock itself — the test can't get a hand in.

The way out is to pull the time source out into an interface and have the test push in an object it controls. This is called test isolation, and let's spell it out: separate the code under test from the outside world it depends on, and let the test care only about the code's own behavior. The object that stands in for a dependency has an umbrella name: test double. There are two big families of doubles, each with a name, both defined in the gMock docs. One with pre-programmed expectations, where the framework checks the calls, is a mock. One with a working implementation that just takes a shortcut is a fake. In this article the two suites each go one way: same code under test, tested once with a mock and once with a fake.

The example lives under `code/examples/vol7/testing/mock-isolation/`, seven files in all. `clock.h` is the interface, `report.h` and `report.cpp` are the code under test, `gmock_tests.cpp` and `catch2_tests.cpp` are the two suites, and the remaining CMakeLists.txt handles compiling and registration, with the build commands and the points to look at in README.md. The code quoted in this article is pulled verbatim out of the example, so you can check it against the directory; commands and output are recorded as they came out, and things that shift around like paths and seeds we'll cover at the end.

By the end of this article you'll be able to pull a specific dependency out into an interface, you'll tell what a mock and a fake each are and when each fits, you'll write `MOCK_METHOD` and `EXPECT_CALL`, and you'll have seen the failure output gMock gives when an expectation goes unmet.

## Report needs to know what time it is

Let's lay the problem out. `add` and `join` don't look at the outside world: arguments in, result out, with no step in between that has to ask anyone. `stamp()` is different — it has to know what time it is, and the answer to that changes every moment. Here are two functions under test where one takes only its arguments as input and the other hides the outside world in its input too, so the way you test them has to change as well.

That's also why pure functions are easy to test. In the world of `add` and `join` there's nobody else: call directly, compare directly, and doubles and interfaces never come into it. The moment a dependency shows up, the testing approach has to level up, and that upgrade is what this article is about.

Suppose `stamp()` goes straight to the system clock; the test has no say in what comes back. Run it at ten o'clock and the assertion is written against the ten o'clock value. Run it again at three in the afternoon and the same assertion is wrong. And there's no way to get `stamp()` tested frozen at an instant we name either: the system clock takes no instructions — tell it to stop and it won't.

Test isolation is built for exactly this, and we do it in two steps: pull the dependency out into an interface, and let the code under test know only the interface. Then at test time push in an object you control — the test decides who stands behind the interface, and the object that steps in is the test double. How mock and fake split the work among doubles we'll unfold in their own sections; for now one thing is settled: whichever kind of double you use, the code under test doesn't change a single line, it still knows only the interface.

Let's get a first look at the four classes that carry the article. `Clock` is the interface, with nothing but a pure virtual `now()`. `Report` is the code under test: its constructor takes a `const Clock&`, and `stamp()` uses it to build the string. The other two are the double classes, coming further down.

Each suite builds its own double class, one `MockClock` and one `FixedClock`, both inside their own test file. The code under test takes up two files, `report.h` and `report.cpp`, and we'll look at them one at a time.

## Pull the dependency out into an interface

`clock.h` is seven lines in all, quoted here in full:

```cpp
#pragma once

class Clock {
  public:
    virtual ~Clock() = default;
    virtual int now() const = 0;
};
```

There's only one function in the interface, and let's take it apart. The `= 0` at the end of `now()` declares it a pure virtual function, meaning the interface itself provides no implementation and every class that inherits `Clock` has to answer "what time is it" for itself. The function is marked `const` because answering that question doesn't need to change its own state. The destructor is written virtual, with `= default` letting the compiler generate the default version — that's the usual spelling for an interface class, so that when someone later deletes an object through a pointer to the interface, destruction still lands on the real type.

`Clock` is an abstract type. A pure virtual function has no implementation, so you can't create an object of `Clock` itself; whatever stands behind the interface is always some implementation class. `Report` storing a reference rather than a value lines up with that too: an abstract type can't be taken by value, and what we want to hook onto is "some implementation" — a reference does exactly that, without copying and without owning.

The interface having only one method, `now()`, isn't us being lazy. The cost of a double is proportional to the size of the interface: the smaller the interface, the easier the double is to write. When we get to choosing mock or fake later, we'll come back to this measure.

The interface isn't fixed forever either. If `stamp()` needs to glue the date in too tomorrow, we add one method to `Clock`, each of the two doubles gains a line of implementation, and `Report`'s constructor doesn't move. The cost of the change stays concentrated on the double side, with the code under test untouched — that's the freedom pulling out an interface buys.

`report.h` and `report.cpp` are the code under test, also quoted in full:

```cpp
#pragma once

#include <string>

#include "clock.h"

class Report {
  public:
    explicit Report(const Clock& clock) : clock_(clock) {}
    std::string stamp() const;

  private:
    const Clock& clock_;
};
```

```cpp
#include "report.h"

std::string Report::stamp() const {
    return "at " + std::to_string(clock_.now());
}
```

Let's also trace the include chain across the two headers. The `#pragma once` at the top of `clock.h` keeps the same header from being expanded twice. `report.h` includes `clock.h` because both the member `clock_` and the constructor parameter need the `Clock` type, so the definition has to be in place. `report.cpp` includes `report.h`, and the implementation of `stamp()` is a single line.

Let's read the constructor line. The parameter is `const Clock&`, a const reference, and `Report` stores it into the member `clock_`. What's stored is a reference, not a copy: `Report` doesn't hold a `Clock`, it just points at one and looks. `explicit` blocks implicit conversions, so only `Report report(clock)` builds one.

What `stamp()` does fits in one line: `clock_.now()` asks the time, `std::to_string` turns it into a string, and it's glued onto `"at "` and returned. Notice how it asks: the static type of `clock_` is `Clock`, and `Report` knows only the `now()` on the interface — whether the system clock or something else stands behind the interface at that moment, `stamp()` doesn't know and doesn't need to. Whatever implementation the test pushes in, that's what it uses.

This is the premise both suites share. Passing a dependency in from outside has a name, dependency injection; it sounds like a framework feature, but one reference parameter does the whole job: constructor takes the interface, member stores the reference, done. We don't bring in a base-class pointer, we don't set up a registration mechanism, and we don't write a config file — a C++ reference finishes the work.

::: warning Keep an eye on the reference's lifetime
`Report`'s member is a `const Clock&`, and it doesn't extend anyone's lifetime — the double has to outlive it. Both suites arrange things the same way: the double object is built before the `Report`, and on leaving the test case objects are destroyed in reverse declaration order, so `report` goes first while `clock` is still there. The order is safe by construction.

If the double were built in some other function, it would be gone the moment that function returns, the reference in `Report` would point at an object that no longer exists, and calling `stamp()` again would be undefined behavior. Writing the double and the code under test in the same scope is the arrangement with the least to worry about.
:::

## mock: how to use gMock

Of the two suites, the mock one uses GoogleTest. Opening the gMock for Dummies doc, the definition it gives a mock object goes like this:

> A **mock object** implements the same interface as a real object (so it can be used as one), but lets you specify at run time how it will be used and what it should do (which methods will be called? in which order? how many times? with what arguments? what will they return? etc).

In our words: a mock object implements the same interface as a real object, so it can be used as one, but we can specify at run time how it will be used and what it should do — which methods get called, in what order, how many times, with what arguments, returning what. That definition lists everything a mock can do, and this article takes two of them: fixing the return of one call, and fixing how many times a call comes in.

Let's also say a word about how gMock and GoogleTest relate. The same doc says gMock is a library for creating mock classes and using them, and the person who wrote the doc adds that calling it a framework is just to sound impressive. It lives in the same repo as GoogleTest, so the v1.18.0 the example pulls brings both down in one go, and the link target `GTest::gmock_main` is in there too. The FetchContent declaration and version pinning were covered in [FetchContent and CPM.cmake][fetch-cpm]. Wiring up GoogleTest got a walk-through in [Choosing a Test Framework][ch04-01], and this article won't reprint it.

`gmock_tests.cpp` is the mock suite, quoted in full:

```cpp
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include "report.h"

class MockClock : public Clock {
  public:
    MOCK_METHOD(int, now, (), (const, override));
};

TEST(ReportTest, UsesClock) {
    MockClock clock;
    EXPECT_CALL(clock, now()).WillOnce(testing::Return(42));
    Report report(clock);
    EXPECT_EQ(report.stamp(), "at 42");
}
```

Let's start reading with `MockClock`. It inherits `Clock`, and the class body is a single macro line. `MOCK_METHOD` generates the implementation of `now()` for us: calls get recorded, the return value comes from the expectation, and we don't write a line of implementation. The macro takes three or four arguments; the example uses four: the return type `int`, the method name `now`, the parameter list `()`, and a final group of parentheses holding the qualifiers `const, override`. The `now()` in the interface is `const`, so the mocked implementation is marked `const` too, and `override` says it overrides a virtual function from the base class. When there are no qualifiers to write, that last group of parentheses is dropped whole and the macro takes three arguments.

The number 42 means nothing special; the test picked it. The interface says `now()` returns `int`, so any `int` the double returns is legal, and we picked 42 because it's easy to recognize — the assertion then reads `"at 42"` and matches at a glance. Another number works too, as long as the expectation and the assertion change together.

Let's lay out how the two headers relate to the link target as well. `#include <gmock/gmock.h>` supplies `MOCK_METHOD` and `EXPECT_CALL`; `#include <gtest/gtest.h>` supplies `TEST` and `EXPECT_EQ`. You need both. The link goes against `GTest::gmock_main`, whose `main` initializes gMock along with GoogleTest, so the test file still doesn't write a `main`.

The `EXPECT_CALL` line sets the expectation. The doc is very direct about the macro taking two arguments; here's the original sentence:

> The macro has two arguments: first the mock object, and then the method and its arguments.

The first argument is the mock object, then the method and its arguments — `clock` and `now()` in the example. The `.WillOnce(testing::Return(42))` that follows fixes what this one call returns; `testing::Return` is a gMock action and 42 is the value it carries back. The doc also gives the general form: `EXPECT_CALL(mock_object, method(matchers))` can be followed by `.Times(cardinality)` to set the count, `.WillOnce(action)` to fix one call, `.WillRepeatedly(action)` to fix the rest. This article uses `WillOnce`; `Times` shows up in the next section. The parameter list slot can take finer matching conditions too, but `now()` here has no parameters, so the parentheses stay empty and we won't unfold the finer spelling.

There's also one hard rule about order, and the same doc calls it out specifically. Two original sentences, side by side:

> **Important note:** gMock requires expectations to be set **before** the mock functions are called, otherwise the behavior is **undefined**.
>
> This means `EXPECT_CALL()` should be read as expecting that a call will occur *in the future*, not that a call has occurred.

Expectations must be set before the mock functions are called, otherwise behavior is undefined — that's the order we keep when setting expectations. `EXPECT_CALL()` should be read as expecting that a call will occur *in the future*, not that a call has occurred. The example's test body follows that order, and let's read it top to bottom: set the expectation, build the `Report`, call `stamp()`, check the result. What really matters is that the expectation is in place before `stamp()` runs, and the example puts it before the constructor.

Let's take another look at the assertion at the end of the test case. `EXPECT_EQ(report.stamp(), "at 42")` is an ordinary GoogleTest assertion, used just like the `EXPECT_EQ(add(2, 3), 5)` in [Choosing a Test Framework][ch04-01]. The mock returns 42 per the expectation, `stamp()` assembles `"at 42"`, the two sides match, and the test case passes. The two arguments of `TEST(ReportTest, UsesClock)` form the test name, which that article covered too.

The `testing` in `testing::Return(42)` is gMock's namespace, where all the action classes live. The example writes the full name instead of opening the namespace with `using`; it costs a few characters when reading and keeps the global namespace clean. We follow that spelling.

Build it and run once, and the test-case block plus the summary at the end look like this:

```text
[----------] 1 test from ReportTest
[ RUN      ] ReportTest.UsesClock
[       OK ] ReportTest.UsesClock (0 ms)
[----------] 1 test from ReportTest (0 ms total)

[----------] Global test environment tear-down
[==========] 1 test from 1 test suite ran. (0 ms total)
[  PASSED  ] 1 test.
```

One test case, one assertion, `PASSED`. The mock did just one thing here: when `stamp()` asked the time, it answered 42 as agreed. Let's walk the expectation along with the call: `clock_.now()` inside `stamp()` issues the call, gMock matches it against the expectation set at the top of the test case, and on a match it runs the `WillOnce` action, which is how 42 comes back. As the test case wraps up, gMock checks the count — one required, one actual, they match — and the output above is the result of that check.

Let's get familiar with the skeleton of the output too. Lines starting with `[----------]` report the group and timing, `[ RUN      ]` starts a test case, `[       OK ]` says it passed, and the `[  PASSED  ]` at the end is the summary. The failure section of Choosing a Test Framework showed the first half of this format; here it is in its success shape.

`MockClock` is built inside the test body, so it's destroyed when the test case ends and the check completes with it. The next test case builds its own double and minds its own expectations, with no cross-contamination. Writing the double inside the test body rather than outside is exactly what we care about: the expectation lives and dies with the test case and doesn't leak into another one.

## When an expectation isn't met

A mock checks more than return values; it checks call counts too. To see how a count gets into an expectation, let's run an experiment: change the expectation to require two calls by appending `.Times(2)`, so `now()` has to come twice, while `stamp()` still calls it only once. The experiment goes in a scratch file `gmock_fail.cpp` with the test case renamed `ExpectsTwoCalls`; it didn't go into the example directory, and building and running it directly makes gMock print a long stretch, quoted here in full:

```text
Running main() from gmock_main.cc
[==========] Running 1 test from 1 test suite.
[----------] Global test environment set-up.
[----------] 1 test from ReportTest
[ RUN      ] ReportTest.ExpectsTwoCalls
/tmp/mockdemo/gmock_fail.cpp:13: Failure
Actual function call count doesn't match EXPECT_CALL(clock, now())...
         Expected: to be called twice
           Actual: called once - unsatisfied and active

[  FAILED  ] ReportTest.ExpectsTwoCalls (0 ms)
[----------] 1 test from ReportTest (0 ms total)

[----------] Global test environment tear-down
[==========] 1 test from 1 test suite ran. (0 ms total)
[  PASSED  ] 0 tests.
[  FAILED  ] 1 test, listed below:
[  FAILED  ] ReportTest.ExpectsTwoCalls

 1 FAILED TEST
```

Let's read it line by line. The first line says `main` comes from gmock_main, which is where linking `GTest::gmock_main` shows up. Under `[ RUN      ]` sits the failure itself: the file and line point at line 13 of the scratch file, then the line `Actual function call count doesn't match EXPECT_CALL(clock, now())...` names the expectation that didn't line up.

The next two lines lay the numbers out. `Expected: to be called twice` is the expectation, asking for two. `Actual: called once` is reality, one came in. The trailing `unsatisfied and active` describes the state of the expectation: not satisfied, still in effect. As the test case ends, gMock digs out the unmet expectations and checks them, and the failure gets reported in this block. Now the summary at the end: `[  PASSED  ] 0 tests.` and `[  FAILED  ] 1 test`, followed by the name of the failing test case, `ReportTest.ExpectsTwoCalls`, which matches the two arguments of the `TEST` macro in the scratch file.

There's no return value in the failure message. What string `stamp()` assembled gets not one word of mention; everything reported is about calls — expected count against actual count. The GoogleTest failures in [Choosing a Test Framework][ch04-01] print both sides of the expression, so whether the values are right is visible at a glance. A mock failure prints the count, so whether the call happened as agreed is visible at a glance. There's a sentence in the gMock docs that speaks right to this; here it is:

> a mock allows you to check the *interaction* between itself and code that uses it.

What a mock lets us check is the interaction between itself and the code that uses it. Call counts are part of the interaction, and the count is part of the expectation too: `WillOnce` doesn't spell out a count but carries the sense of one call on its own, while `.Times(2)` says the count out loud, and one short of that isn't satisfaction. From here on, when you read a mock failure there's a direction to go: it's checking whether calls happened as agreed, with return values a step behind.

When the experiment is done, just delete the scratch file; the example was never touched. To actually fix this failure there are two roads: change the expectation back to one, or make the test case really call twice. Which is right depends on the behavior `Report` ought to have. `stamp()` should only ask the time once to begin with, so the expectation is what's wrong. If it ought to ask twice, then the code under test is what's wrong. The expectation writes "how many it should be" in plain words, and when we fix it we fix it against those words.

If this kind of failure ever happens in your own project, run ctest with `--output-on-failure` — [Choosing a Test Framework][ch04-01] covered it — and ctest pastes the failing test case's output as it came out right after its own result line. The gMock expectation report sits in the middle of that, and you don't have to go back and run the test program separately.

Put the two outputs side by side and the shape holds up. On success it's `[  PASSED  ] 1 test.`; on failure it's `[  PASSED  ] 0 tests.` plus `[  FAILED  ] 1 test`, and the failing test case list comes after that. From now on, when scanning gMock output, set the tone from the two words `PASSED` and `FAILED`, then read into the middle for detail.

## fake: writing your own is fine too

The other suite doesn't call in a framework; we write the double ourselves. This kind of double is called a fake, and the gMock docs define it like this:

> **Fake** objects have working implementations, but usually take some shortcut (perhaps to make the operations less expensive), which makes them not suitable for production. An in-memory file system would be an example of a fake.

In our words: a fake carries a working implementation, but usually takes some shortcuts — maybe to make operations less expensive — which makes it unsuitable for production; an in-memory file system is an example. Let's unfold that example: the file system's reads and writes are all real, only the files sit in memory instead of touching disk, which is much faster and much simpler, at the price of disappearing on power loss and being unusable in production. Apply that definition to our scene: the system clock is the real implementation, but what the test needs is just a number it controls, so write a clock that takes a shortcut. `catch2_tests.cpp` quoted in full:

```cpp
#include <catch2/catch_test_macros.hpp>

#include "report.h"

class FixedClock : public Clock {
  public:
    explicit FixedClock(int value) : value_(value) {}
    int now() const override { return value_; }

  private:
    int value_;
};

TEST_CASE("report uses the injected clock", "[report]") {
    FixedClock clock(42);
    Report report(clock);
    REQUIRE(report.stamp() == "at 42");
}
```

`FixedClock` is an ordinary small class, and let's read it through: the constructor takes an integer and stores it in `value_`, `now()` returns it, one line of implementation inside the class body. No macros, no expectations, and no mock library to link. The test case side is ordinary Catch2, covered in [Catch2 Basics][ch04-02]: `TEST_CASE` starts the case, the second string attaches tags, `REQUIRE` checks an assertion. `FixedClock clock(42)` hands 42 in, and `REQUIRE(report.stamp() == "at 42")` checks the string that 42 assembles through `stamp()`.

Build and run it, and the output looks like this:

```text
Randomness seeded to: 3526931393
===============================================================================
All tests passed (1 assertion in 1 test case)
```

One assertion, one test case, passed. The random seed line at the top comes with every Catch2 run; we covered where it comes from in [Catch2 Basics][ch04-02], and it doesn't matter here.

Put the two suites side by side and the difference is clear. `MockClock`'s class body is one macro line; `FixedClock` needs its own constructor, member, and implementation — a few more lines, and every one of them is plain C++ that needs no macro knowledge to read. What they check differs too. The mock suite sets an expectation and complains if the call count is off. The fake suite has only an ordinary assertion, so it doesn't know how many times `now()` was called; to know that you'd add a counting member to the class yourself. What this example needs is a single fixed number, and a few lines of fake is enough. If some day you need to check how many times and in what order `now()` gets called, the mock's expectations are the handy tool.

Checking counts on a fake is possible too: add a counting member to the class, increment it inside `now()`, and check its value at the end of the test case. That's doing the interaction check by hand, and once expectations pile up, the work catches up to what gMock gives you for free. This example doesn't need a count; mentioning it gives you a sense of scale.

Let's also say where a fake lives: inside the test file, not in production code. Look at everything `FixedClock` has — a constructor and an integer member — and nobody uses it outside the test. A fake like the in-memory file system can do real work too, and it only does it in tests. A fake is the shortcut-taking family of doubles.

There's one more piece of reality to state on the Catch2 side: it doesn't ship a mock library itself, and there's no official binding of gMock for it. If you want to stand in for a dependency in a Catch2 test case, writing a class by hand is the most direct road, and that's where `FixedClock` comes from. The two suites each link their own main and don't mix, and we'll look at the example's CMakeLists in two pieces.

Let's look at the first four lines of the CMakeLists, where the project and the test list get set up:

```cmake
cmake_minimum_required(VERSION 3.20)
project(mock_isolation CXX)
enable_testing()
set(CMAKE_CXX_STANDARD 20)
```

`enable_testing()` gives the build tree a test list; without it ctest says there are no tests to run. The details of its placement and role were covered in [Choosing a Test Framework][ch04-01]. We set `CMAKE_CXX_STANDARD` to 20; the `override` and `= default` this article uses are features that have been around for ages, so this standard builds them without trouble. The registration section is the following:

```cmake
add_library(report report.cpp)
target_include_directories(report PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

add_executable(gmock_tests gmock_tests.cpp)
target_link_libraries(gmock_tests PRIVATE report GTest::gmock_main)

add_executable(catch2_tests catch2_tests.cpp)
target_link_libraries(catch2_tests PRIVATE report Catch2::Catch2WithMain)
list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(Catch)
include(GoogleTest)
gtest_discover_tests(gmock_tests)
catch_discover_tests(catch2_tests)
```

The `report` library compiles the code under test into it, with the include directory set to `PUBLIC`, so the two test executables linking it can find `clock.h` and `report.h`. Let's read the division of labor across these lines. `gmock_tests` links `GTest::gmock_main` and `catch2_tests` links `Catch2::Catch2WithMain`; each side gets its own `main`, so neither test file writes an entry point. The two discovery functions register test cases with CTest; how each discovers was covered in [Choosing a Test Framework][ch04-01] and won't be repeated here. The FetchContent section follows the spelling from chapter 2, with versions pinned in `GIT_TAG`: GoogleTest at v1.18.0 and Catch2 at v3.16.1. Let's run `ctest -N` to list without running:

```terminal
$ ctest -N
Test project /tmp/mockdemo/build
  Test #1: ReportTest.UsesClock
  Test #2: report uses the injected clock

Total Tests: 2
```

Now run it for real and look at the summary:

```terminal
$ ctest
100% tests passed out of 2

Total Test time (real) =   0.01 sec
```

Two tests listed together: one mock test case and one fake test case, and we see that they're independent — neither depends on the other. The two excerpts come from two runs, `ctest -N` and `ctest`; on a real run, the two test names are preceded by the same `Test #1` and `Test #2` progress lines.

Let's double-check the names. `ReportTest.UsesClock` in CTest is formed from the two arguments of the `TEST` macro, and `report uses the injected clock` is the string in `TEST_CASE`; what gets registered is the name written in the test file, and Choosing a Test Framework pairs them the same way.

## How to choose

Both mock and fake hold up, so here's how to choose by the situation in front of you:

| Situation in front of you | Which one | Why |
| --- | --- | --- |
| You need to check interaction: whether a call happened, how many times, in what order | mock | The expectation is the call itself, and it complains when the count is off |
| You just need a return value you control | fake | A few lines of implementation is enough, and the assertion stays ordinary |
| The interface is small, the implementation is a few lines | fake | The class is short, the test case is short, and there's no macro to learn |
| The interface is large, the expectations complex | gMock | The framework takes over expectations like counts and arguments, while a hand-written double has to record them in members itself |

Let's unfold the reasons in the table. Interaction is the mock's home turf; that string of questions in the definition — which methods, what order, how many times, what arguments — is all about interaction, and gMock turns them into expectations that complain when unmet. The fake's home turf is providing a working implementation; what this example needs is one number, `FixedClock` finishes in a few lines, and the assertion still reads as an ordinary `REQUIRE`. The size of the interface weighs the maintenance cost: `Clock` has one method and writing an implementation by hand is no trouble; if the interface had a dozen methods, you'd be hand-writing every double, and gMock's macro would save the effort.

There's common ground too. Both suites stand on the same premise: the dependency is pulled out into an interface. Without `Clock` pulled out, neither `MockClock` nor `FixedClock` has anywhere to plug in; `Report`'s constructor takes a `const Clock&`, which is what lets a double be passed in. Do the pull-out step first, and later, switching to mock, to fake, or back to the real implementation doesn't touch a line of the code under test.

Time isn't the only dependency either. Network requests, database connections, random number generators can all have an interface pulled out the same way, gathering the "ask the outside world" step into one place. Pull a `next()` out for a random number generator, for instance, and the fake gives a fixed value while the mock checks the calls — same road as `Clock`. We're using time as the example here, and the road itself isn't tied to one scene.

We can also play through a hypothetical. Suppose `Report` gains a detailed mode tomorrow and one `stamp()` has to ask the time twice; the mock suite just changes the expectation to `.Times(2)` and keeps going, exactly the spelling from the experiment earlier. Over on the fake side 42 isn't enough any more, and you'd have to come up with another way to tell the two calls apart. Change the scene and the cost on each side becomes visible, so choose by scene, not by name.

When choosing we're not ruling on whether mock or fake is right or wrong — both are legitimate spellings, both are common in the community, so pick by the job in front of you. This article only walked through the basics of `MOCK_METHOD` plus `EXPECT_CALL`; gMock has a much larger stretch of advanced spellings we haven't unfolded, so flip through the docs when you need them.

The chapter has one article left, Coverage and Embedded Testing (as planned; see the [chapter index][ch04-index] for the list). Up to here we've got a road for writing tests standing: how to pick a framework, how to write a test case, how to lay out advanced spellings, how to keep dependencies apart.

## On reproducible output

Things that shift follow the run. The seed line at the top of the Catch2 output, `Randomness seeded to: 3526931393`, changes with each run, and the test case order can shift with it; [Catch2 Basics][ch04-02] covered why. The paths are all from that time: `/tmp/mockdemo` was the directory holding the project and the scratch experiment, the build tree is in the `build/` under it — that's what the earlier `Test project /tmp/mockdemo/build` line points at — and `/tmp/mockdemo/gmock_fail.cpp` is where the failure experiment file lived. Run it yourself and the paths are your own. `(0 ms)` and `Total Test time (real) =   0.01 sec` follow the machine and the load, so don't read them as performance numbers.

What doesn't change: the test case count on a gmock pass is 1, and GoogleTest doesn't print an assertion count. The two lines in the failure output, `Expected: to be called twice` and `Actual: called once - unsatisfied and active`, don't move as long as the source doesn't. Catch2's `1 assertion in 1 test case`. ctest's 2 and `100% tests passed out of 2`. Line numbers are decided by the source; the example files don't move, so the line numbers don't either. We didn't keep the scratch file from the failure experiment, so line 13 follows whatever file you write.

Two small details worth pointing out so they don't get misread. The `(0 ms)` in both gmock outputs is the test case time, rounded to the millisecond, and most of the time it's just 0. ctest's `Total Test time` counts the several process launches too, so it grows on a slow machine. gMock's output has no random seed and Catch2's does; the two put out formats of their own.

## The accompanying example

The example is under `code/examples/vol7/testing/mock-isolation/`; let's go through it file by file. `clock.h` is the `Clock` interface, a pure virtual `now()` plus a virtual destructor. `report.h` and `report.cpp` are the code under test: the constructor takes a `const Clock&`, and `stamp()` assembles the string. `gmock_tests.cpp` builds `MockClock` with `MOCK_METHOD`, sets an expectation with `EXPECT_CALL`, and checks that `stamp()` assembles `"at 42"`. `catch2_tests.cpp` hand-writes `FixedClock`, also returning 42, and checks the result with `REQUIRE`. `CMakeLists.txt` pulls GoogleTest v1.18.0 and Catch2 v3.16.1 with FetchContent, builds one `report` library and two test executables. README.md has the build commands and four points to look at, and those points match the behaviors this article talks about. The files line up with the body too: the interface and the code under test are in the first two sections, the mock test file is covered with the two mock sections, the fake one with the fake section, and the two CMake pieces were quoted inside the fake section.

The build commands, taken from the README:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
```

The first configure needs a network connection to clone the two frameworks; [Choosing a Test Framework][ch04-01] covered that trip. If you want to see the output of the two test programs directly, the README has that too: `./build/gmock_tests` and `./build/catch2_tests`. To see a mock failure yourself, change the expectation in `gmock_tests.cpp` to `.Times(2).WillRepeatedly(testing::Return(42))`, leave `stamp()` called only once in the test case, rebuild, and run `build/gmock_tests` directly instead of going through ctest — the screen shows the `Expected: to be called twice` block from earlier.

## References

- [gMock for Dummies][gmock-dummies]: the definitions of mock and fake, the reminder that expectations go before the call, and the two arguments of `EXPECT_CALL` all come from here.
- [gMock Cookbook][gmock-cookbook]: `MOCK_METHOD` taking three or four arguments, with the fourth holding qualifiers, comes from here.
- [googletest repo][gtest-repo]: the v1.18.0 tag the example pins lives here; gMock ships in the same repo as GoogleTest, and this is the copy that provides the `GTest::gmock_main` target.

[prev]: 03-catch2-advanced.md
[ch04-index]: index.md
[ch04-01]: 01-framework-selection.md
[ch04-02]: 02-catch2-basics.md
[fetch-cpm]: ../chapter02-dependencies/02-fetchcontent-and-cpm.md
[gmock-dummies]: https://github.com/google/googletest/blob/main/docs/gmock_for_dummies.md
[gmock-cookbook]: https://github.com/google/googletest/blob/main/docs/gmock_cook_book.md
[gtest-repo]: https://github.com/google/googletest
