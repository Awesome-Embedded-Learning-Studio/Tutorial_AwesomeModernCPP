---
chapter: 2
order: 4
title: "C++ Bitwise Operations: From Binary to Bitmasks"
description: "Learn C++ bitwise operations, masks, and bit fields through three display switches in an editor."
difficulty: beginner
platform: host
cpp_standard: [14, 20]
reading_time_minutes: 14
prerequisites:
  - Basic Data Types
  - Conditional Statements
tags: [cpp-modern, host, beginner, 入门, 基础]
translation:
  source: documents/vol1-fundamentals/ch02/04-bitwise-operations.md
  source_hash: c6e06ea88134229891ae54826435ef7d0a61901cd2fd2892c07b69064ca16b4d
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 3740
---

# C++ Bitwise Operations: From Binary to Bitmasks

Suppose we give the editor three display options: show line numbers, word wrap, and show whitespace. If these are only used inside the program, three `bool` values would be fine. Now add a requirement: the settings file has a single integer that stores these three options. When we read `5`, how do we know which ones the user turned on? And when we turn off line numbers, how do we make sure we don't accidentally turn off whitespace too?

## Counting from the right: the rightmost bit is bit 0

Let's agree on what the lowest three bits mean. The rightmost one is bit 0; going left we have bit 1 and bit 2:

| Bit number | 2 | 1 | 0 |
| --- | --- | --- | --- |
| Display option | Whitespace | Word wrap | Line numbers |
| Low three bits of `5` | 1 | 0 | 1 |

So `5` means line numbers and whitespace are on, and word wrap is off. In code we can write this number as `0b101u`: `0b` is the prefix for a binary literal (since C++14), and with the `u` suffix this small literal has type `unsigned int`. Writing only three bits doesn't mean the variable only has three bits; the bits omitted on paper are the zeros on the left.

Bits 0, 1, and 2, when each is turned on alone, have the values `1`, `2`, and `4`. If the config file stores `6`, we can first split it into `4 + 2` and see that whitespace and word wrap are on. Below we'll use masks to directly ask "is bit 1 on?" instead of having to split the whole number every time.

## Align first, then compute bit by bit

Let's compare `0b0101u` and `0b0011u`. Below we only copy the low four bits; first work out the rightmost column yourself:

| Operation | How each bit is computed | Low four bits of the result |
| --- | --- | --- |
| `a & b` (AND) | Keep `1` only when both sides are `1` | `0001` |
| `a \| b` (OR) | Write `1` when at least one side is `1` | `0111` |
| `a ^ b` (XOR) | Write `1` only when the two sides differ | `0110` |
| `~a` (NOT) | Swap `0` and `1` | `1010` |

`~` flips every bit of the entire unsigned value, including the higher bits not shown in the table. There's another easy slip: `&` works bit by bit, while `&&` tests truth. With the two numbers from the table, `a & b` gives the integer `1`, while `a && b` gives `true`, because both numbers are nonzero. Try `0b0100u` and `0b0010u` instead: both are nonzero, but no bit is `1` in both.

Shifts use `<<` and `>>`. For the `unsigned int` used in this article, a left shift fills the right side with `0`, a right shift fills the left side with `0`, and bits shifted out are dropped. For example, `0b0101u << 1` gives `0b1010u`, and `0b0101u >> 1` gives `0b0010u`. Let's first use a left shift for something concrete: move the `1` in `1u` to a chosen position.

```cpp
const unsigned int kLineNumbers = 1u << 0;
const unsigned int kWordWrap = 1u << 1;
const unsigned int kShowWhitespace = 1u << 2;
```

These three numbers are called **masks**. The low three bits of `kWordWrap` are `010`, and that `1` points at the position we care about. `flags` stores the switch states, while a mask stores which bits we intend to operate on; don't treat these two numbers as the same thing.

## Check the switch, then change it

Go back to the opening `flags = 0b101u`. AND it with `010` and the result is `000`, which says word wrap is off. Put the test in an `if`: `if ((flags & kWordWrap) != 0u)`. Whatever the other two bits were, they don't affect this check.

To change the state, use the same masks:

| What to do | How to write it | Why the other bits don't change |
| --- | --- | --- |
| Turn on word wrap | `flags \|= kWordWrap` | The other bits are OR'd with `0` |
| Turn off line numbers | `flags &= ~kLineNumbers` | After the complement, the other bits are AND'd with `1` |
| Toggle whitespace | `flags ^= kShowWhitespace` | The other bits are XOR'd with `0` |

Clearing a bit deserves a second look. `flags & kLineNumbers` does use bitwise AND, but it **keeps only the line-number bit**. That bit is exactly the one we want to clear, so first flip the mask with `~`, then AND.

Work through the opening `101` by hand: the line-number mask is `001`, and after flipping it the low three bits are `110`. Then `101 & 110` gives `100`: the rightmost line-number bit becomes `0`, and the leftmost whitespace bit is still there. Turning line numbers off a second time still leaves `100`. If we apply `flags ^= kLineNumbers` twice to the original `101`, the second application flips the line-number bit we just turned off back on. When the request is "turn off line numbers", we can't substitute a toggle.

If we want to check line numbers and word wrap together, we can combine `kLineNumbers | kWordWrap` into `mask`. `(flags & mask) != 0u` asks "is at least one on"; `(flags & mask) == mask` asks "are they both on". For example, if only word wrap is on, the first is true and the second is false.

## Hands-on: turn off only line numbers

Save this as `editor_flags.cpp` (host, C++14 and later). First turn on line numbers and word wrap, then turn off line numbers, and see whether word wrap got turned off too.

```cpp
#include <iostream>

int main()
{
    const unsigned int kLineNumbers = 1u << 0;
    const unsigned int kWordWrap = 1u << 1;
    unsigned int flags = kLineNumbers | kWordWrap;
    flags &= ~kLineNumbers;

    if ((flags & kLineNumbers) != 0u) {
        std::cout << "line numbers: on\n";
    } else {
        std::cout << "line numbers: off\n";
    }

    if ((flags & kWordWrap) != 0u) {
        std::cout << "word wrap: on\n";
    } else {
        std::cout << "word wrap: off\n";
    }
}
```

```bash
g++ -std=c++14 -Wall -Wextra -o editor_flags editor_flags.cpp
./editor_flags
```

If MinGW GCC produces `editor_flags.exe`, include the `.exe` suffix when running.

Expected output:

```text
line numbers: off
word wrap: on
```

Try deleting the `~` in `flags &= ~kLineNumbers` and running again. The line numbers you meant to turn off stay on; compare `011` and `001` on paper to see where the other bit disappeared.

## Several consecutive bits can also store a small integer

The editor gets a font-size level, allowed to be `0` to `3`. Bits 0 through 2 are already used for switches, so we store the level in bits 3 and 4. Suppose the settings value is `0b1'10'011u`: the rightmost `011` is still the three switches, the middle `10` is the level, and the leftmost `1` is reserved for other settings. The single quotes only group digits for us and don't affect the value.

To read the level, first clear the other bits with a mask, then shift right by 3 to move `10` down to the lowest two bits. Shifting right alone would bring the `1` on the left down with it, giving binary `110`, which is `6`.

```cpp
unsigned int settings = 0b1'10'011u;
const unsigned int kFontMask = 0b11u << 3;
const unsigned int old_font = (settings & kFontMask) >> 3;  // 2

settings = (settings & ~kFontMask) | (1u << 3);              // 0b1'01'011u
const unsigned int new_font = (settings & kFontMask) >> 3;  // 1
```

Writing the level takes one extra step: clear the old two bits first, then shift the new value into place. If you skip the clear, the old `10` OR'd with the new `01` becomes `11`. The level `1` written here is known to be between `0` and `3`; if the level comes from input, check that it fits in two bits first, so it doesn't spill over into the neighboring settings after shifting.

## Two easy-to-miss edge cases

::: warning Parenthesize the mask expression when combining bitwise operations and comparisons
`flags & mask != 0u` parses as `flags & (mask != 0u)`. For example, with `flags` equal to `010` and `mask` also `010`, we meant to check bit 1, but without parentheses `flags` is AND'd with `1`, which checks bit 0 instead. Write `(flags & mask) != 0u`.
:::

The shift amount can't be negative, and can't reach or exceed **the width of the promoted left operand**. For example, on a platform where `unsigned int` is 32 bits, `1u << 31` is valid and `1u << 32` is undefined behavior. If the bit number comes from input, check the range before shifting; the fixed bits 0, 1, and 2 don't have this problem.

:::: details Small integers and shifting negative values (optional reading)

Don't assume from `std::uint8_t` that the complement only happens within 8 bits. On an implementation that provides `std::uint8_t`, `~byte` first promotes the 8-bit unsigned value to `int`, and the result type is also `int`. If you only need the low 8 bits, cast explicitly back to `std::uint8_t`.

Right shift of a signed negative number has also changed rules: before C++20 it was implementation-defined, and since C++20 it computes division rounded toward negative infinity. Using unsigned types for flags lets us avoid carrying these rules around.

::::

## Summary

When you see `flags & mask`, first ask where the `1`s in the mask point; when you see `flags &= ~mask`, first confirm which bits are `1` before the complement. Walking these two lines on paper beats memorizing the whole precedence table. In the next chapter, you can fold repeated mask checks into a function.

## Try it yourself

Exercise 1 is a challenge; if this is your first time, do the last two first. Exercises 2 and 3 can be written directly in `main`.

### Exercise 1 (challenge): find the larger value using only integer arithmetic and bitwise operations

Given two `int` values `a` and `b`, write a function that returns the larger; either one if they are equal. You may use only integer arithmetic, bitwise operations, and integer type conversions to make the choice. You can't use comparison operators (such as `<`, `>`, `==`), `bool`, `!`, `&&`, `||`, or `if`, `switch`, `?:`, loops, `abs`, `std::max`, or similar library functions.

The acceptance environment is x86-64 GCC with C++20 and `-O2` enabled. The body of the function must not contain an unconditional `jmp` or conditional jumps (such as `je`, `jg`); the test code is not subject to this. Test at least two negative numbers, opposite signs, equal values, and both argument orders of `INT_MIN` and `INT_MAX`. You can't rely on signed integer overflow.

Hint: subtracting `int` values directly isn't safe. First think about how wide the difference needs to be, then how to turn the sign bit of the difference into a selection mask.

:::: details Reference solution

Save the function below as `max_without_jump.cpp`. In the acceptance environment `int` is 32 bits, and the difference of two `int` values fits in `std::int64_t`. First convert the difference to a 64-bit unsigned value, then move the top bit down to the lowest bit: a negative difference gives `1`, a nonnegative one gives `0`. Subtract it from `0` and you get an unsigned mask of all `1`s or all `0`s.

Take `INT_MAX` minus `INT_MIN`: the difference is `4'294'967'295`, which doesn't fit in a 32-bit `int`. Here we convert `a` before the subtraction; if you write `static_cast<std::int64_t>(a - b)`, the subtraction already happened in `int`, and the conversion comes too late.

```cpp
#include <cstdint>

int max_without_jump(int a, int b)
{
    const std::int64_t diff = static_cast<std::int64_t>(a) - b;
    const auto sign = static_cast<std::uint64_t>(diff) >> 63;
    const auto mask = 0u - static_cast<unsigned int>(sign);
    const auto lhs = static_cast<unsigned int>(a);
    const auto rhs = static_cast<unsigned int>(b);
    return static_cast<int>((lhs & ~mask) | (rhs & mask));
}
```

When the mask is all `1`s, keep `b`; otherwise keep `a`. The last step uses the C++20 integer conversion rule: converting the corresponding `unsigned int` value back to `int` yields the originally selected number, even when it is negative.

```bash
g++ -std=c++20 -O2 -S -masm=intel max_without_jump.cpp -o max_without_jump.s
```

Open the `.s` file to inspect the function instead of guessing whether the compiler emitted a jump. The no-jump requirement applies to this compiled output, not to C++'s guarantees about this source. For everyday maximums, prefer clarity; the restrictions in this exercise are there to practice masks.

::::

### Exercise 2: change the display options

Keep the three switches from the text and set `flags = 0b0101u`. Turn on word wrap, turn off line numbers, and flip whitespace display, in that order, writing the low four bits after each step. Finally decide whether word wrap and whitespace display are "at least one on" or "both on". Only change the target bit each time.

:::: details Reference solution

```cpp
unsigned int flags = 0b0101u;
flags |= 1u << 1;     // 0111
flags &= ~(1u << 0);  // 0110
flags ^= 1u << 2;     // 0010
const unsigned int kMask = (1u << 1) | (1u << 2);
```

`(flags & kMask) != 0u` is true and `(flags & kMask) == kMask` is false. In the end only word wrap is on.

::::

### Exercise 3: replace only three bits in an integer

Bits 4–6 of `settings = 0b1011'0110u` store the brightness level (`0` to `7`). First read the current brightness with a mask and a right shift, then change the brightness to `5` while keeping every other bit. Write the updated low eight bits and read the brightness again.

:::: details Reference solution

```cpp
unsigned int settings = 0b1011'0110u;
const unsigned int kField = 0b111u << 4;
const unsigned int old_level = (settings & kField) >> 4;
settings = (settings & ~kField) | (5u << 4);
const unsigned int new_level = (settings & kField) >> 4;
```

The original brightness is `3`. Clear the field first, then place `5`; the low eight bits become `1101'0110`, and reading again gives `5`. If you only OR in the new value, the bits that should become `0` in the old field remain.

::::

## References

- [cppreference: built-in bitwise operations and shifts](https://en.cppreference.com/w/cpp/language/operator_arithmetic.html#Bitwise_logic_operators), including the shift rules before and after C++20.
- [cppreference: operator precedence](https://en.cppreference.com/w/cpp/language/operator_precedence.html), for comparing the precedence of comparison and bitwise AND.
- [cppreference: integer literals](https://en.cppreference.com/w/cpp/language/integer_literal.html), including the C++14 `0b` prefix and digit separators.
- [cppreference: integer conversions](https://en.cppreference.com/w/cpp/language/implicit_conversion.html#Integral_conversions), including the C++20 rules for converting back to signed integers.
