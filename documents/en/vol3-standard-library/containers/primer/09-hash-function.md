---
title: "Hash Functions: Turning a Key into an Index"
description: "Part 9 of the data structures primer. std::hash turns an integer, a string, or another type of key into a size_t. libstdc++ returns integers unchanged (the macro is at lines 118–125 of functional_hash.h, the int specialization at line 157). Taking the result modulo the bucket count brings it into the index range. In our experiments, libstdc++'s default policy picks a sequence of prime bucket counts (starting at 13, 29, 59, 127). All 1000 multiples of 100 land at index 0 modulo 100, but they fill all 101 indices modulo 101. We also compare a hand-written 32-bit FNV-1a with std::hash<std::string>."
chapter: 7
order: 9
tags:
  - host
  - cpp-modern
  - 容器
  - 基础
  - 入门
  - beginner
difficulty: beginner
platform: host
reading_time_minutes: 8
prerequisites:
  - "Dynamic Arrays: A Block of Memory That Moves House"
  - "deque's Chunked Layout"
related:
  - "Collisions: Chaining and Open Addressing"
  - "Deep Dive into unordered_map and unordered_set: Hash Tables, Buckets, and Custom Hashing"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/09-hash-function.md
  source_hash: d18b7f37becafbcf7a362ababa141a74f594dfcd802bd7cf040acc3d55bd15a2
  translated_at: '2026-12-29T06:41:17+00:00'
  engine: anthropic
  token_count: 2831
---

# Hash Functions: Turning a Key into an Index

The previous article ended with an idea we left hanging: deque computes its index with two steps, division and remainder, so it already jumps straight to it. Could we go further and save even the subscript you write by hand, letting the key compute its own position? The previous articles laid out two old roads: vector and deque jump straight via subscripts, while a linked list walks along holding a key and comparing. A hash table takes jumping one step further: you don't even supply a subscript; the key computes its own position. Pair it with a hash function: the function takes the key and returns an integer, the table takes that integer modulo the total number of slots N to get a slot number, and a lookup is left with one computation plus the old array method of accessing the slot.

![A key's full journey from hash function to slot](./asset/09-hash-function/key-to-bucket.drawio)

How collisions are resolved and how the table grows are for the next two articles; this article covers only the hash function itself.

## The Standard Library Has a Ready-Made Hash Function

The interface is surprisingly small. `std::hash` is a class template, and the standard library provides specializations for common types. The `std::hash` page on cppreference <RefLink :id="1" preview="cppreference, std::hash" /> lists all cv-unqualified arithmetic types, enum types, pointers, `std::nullptr_t`, plus a number of library types such as `std::string` and `std::string_view`. Each specialization gives us a function object: construct one, call it with a key, and the return value is `size_t`. Here's how we do it in our experiments: `std::hash<int>{}(17)`.

Keep one thing in mind: the standard guarantees that the same key gives the same hash value only within a single execution of the program. As the Notes on cppreference <RefLink :id="1" preview="cppreference, std::hash" /> explain, a hash function need not meet any quality criteria beyond the Hash requirements. Some implementations simply use the identity mapping for integers. Some libraries salt their hashes to guard against hash-based denial-of-service attacks. There's no guarantee of consistency across implementations or processes. So use the hash value when you compute it. Don't save it to a file or a database.

Let's run experiment 1. The full program is at `code/examples/vol3/primer_09_hash_fn.cpp`:

```terminal
$ g++ -std=c++23 -O2 primer_09_hash_fn.cpp -o primer_09_hash_fn
$ ./primer_09_hash_fn 1
== std::hash<int> and std::hash<std::string> ==
hash(0) = 0  % 7 = 0
hash(1) = 1  % 7 = 1
hash(2) = 2  % 7 = 2
hash(17) = 17  % 7 = 3
hash("a") = 4993892634952068459  % 7 = 3
hash("b") = 10838281452030117757  % 7 = 0
hash("hello") = 2762169579135187400  % 7 = 4
hash("olleh") = 7066071907862712611  % 7 = 6
== unordered_map bucket_count growth ==
size = 1  bucket_count = 13
size = 2  bucket_count = 13
size = 3  bucket_count = 13
size = 5  bucket_count = 13
size = 8  bucket_count = 13
size = 13  bucket_count = 13
size = 21  bucket_count = 29
size = 34  bucket_count = 59
size = 55  bucket_count = 59
size = 89  bucket_count = 127
```

You can also run it online; it prints the three experiments in order:

<OnlineCompilerDemo
  title="Hash functions live: values, modulo, and bucket growth"
  source-path="code/examples/vol3/primer_09_hash_fn.cpp"
  description="Run it online to see the three experiments in order. Hashing an integer key to itself is a choice libstdc++ makes. The bucket counts 13, 29, 59, and 127 are all prime, and you can compare the results modulo 100 and 101 right on screen."
  allow-run
/>

Let's read through the output line by line. An integer key hashes to exactly its own value — 0 gives 0, 17 gives 17. Strings are a completely different matter: "hello" gives 2762169579135187400, and reversing the letters to "olleh" jumps the value to 7066071907862712611. The last column's modulo-7 results differ too.

To see why integers come back unchanged, open the libstdc++ header `bits/functional_hash.h`. Here's the macro at lines 118–125:

```cpp
#define _Cxx_hashtable_define_trivial_hash(_Tp) 	\
  template<>						\
    struct hash<_Tp> : public __hash_base<size_t, _Tp>  \
    {                                                   \
      size_t                                            \
      operator()(_Tp __val) const noexcept              \
      { return static_cast<size_t>(__val); }            \
    };
```

Now look at line 157, where the macro generates the specialization for `int`. The body of `operator()` is a single statement, `return static_cast<size_t>(__val)`. What goes in comes right back out. This division of labor is deliberate, and the Notes on cppreference <RefLink :id="1" preview="cppreference, std::hash" /> also mention that some implementations use identity hashing. The hash function just turns the key into a `size_t`. The hash table then has to map that value to a valid slot. Let's see what that involves.

## Modulo: Squeezing a Large Integer into the Index Range

Hash values often run to a dozen digits or more, but the table has only N slots. The most common way to get an index is to take the value modulo N, giving a result from 0 through N−1. The last column of the output above uses 7 as the modulus. In practice, the modulus is the table's bucket count. The standard library calls the slots buckets, and you can get their count with `bucket_count()`.

The bucket count isn't chosen arbitrarily. In the second half of experiment 1, we insert elements into a `std::unordered_map<int, int>` in batches, printing `bucket_count()` when the size reaches 1, 2, 3, 5, 8, 13, 21, 34, 55, and 89. The table keeps its 13 buckets through 13 elements. By 21 elements it has 29 buckets, then 59 and 127 later on. The numbers 13, 29, 59, and 127 are all prime, and each is roughly double the previous one. Prime bucket counts are a choice made by libstdc++'s default policy. The standard doesn't specify how to choose them, and other standard library implementations have their own policies.

## A Good Hash Function Spreads Keys Out

Why the preference for primes? Arguing it in the abstract isn't convincing enough; let's build a batch of keys with a regular pattern and actually measure it for you.

```terminal
$ ./primer_09_hash_fn 2
1000 keys (0,100,200,...):
mod 100 : keys landing at index 0 = 1000
mod 101 : keys landing at index 0 = 10  distinct indices used = 101
```

We built a thousand keys, running 0, 100, 200 up to 99900 — every one a multiple of 100. Modulo 100, all thousand land at index 0, and none of the other 99 indices gets anything. Change the modulus to the prime 101 and run again: only 10 land at index 0, and the program counts 101 indices each with keys in it. The reason is right there in the multiplication: every key is an integer multiple of 100, say 700 times 100, so modulo 100 they all give 0. Since 100 and 101 are coprime, the multiple pattern in the key can't make it into the remainder.

![Modulo a composite clusters everything; modulo a prime spreads it out](./asset/09-hash-function/mod-prime-spread.drawio)

What do these experiments tell us to look for in a hash function? It should spread keys across as many different slots as possible, even when the keys follow an obvious pattern. It should also be fast, because every lookup calls it. Identity hashing for integers is extremely fast and leaves the table to handle the distribution by picking a prime modulus. Strings don't give us a ready-made integer, so we have to do some actual mixing. Let's see how.

<StructureTrace kind="modulo" />

## What About Strings: Hand-Writing an FNV-1a

The hash libstdc++ prepares for strings leaves only an interface in the header. `_Hash_impl::hash` at lines 213–218 of `functional_hash.h` calls `_Hash_bytes` with default seed `0xc70f6907`; it's declared at line 49 of `bits/hash_bytes.h`, and the function body hides in the library binary — we won't guess what algorithm it actually uses. What's interesting is that the same file, lines 231–238, has an `_Fnv_hash_impl`, whose comment says "similar to FNV-1a", with default seed 2166136261; the byte-by-byte XOR-then-multiply-by-prime approach does have a place in implementations.

FNV-1a itself is surprisingly short <RefLink :id="2" preview="Landon Curt Noll, FNV Hash" />. The IETF draft `draft-eastlake-fnv` gives the procedure: start with `offset_basis`, then for each byte, XOR it into the hash and multiply the result by `FNV_Prime`. For the 32-bit version, the basis is 2166136261 and the prime is 16777619 <RefLink :id="3" preview="IETF, draft-eastlake-fnv-21, 2024" />. Writing it as specified takes about ten lines:

```cpp
// 32-bit FNV-1a, with constants from IETF draft-eastlake-fnv
std::uint32_t fnv1a_32(const std::string& s) {
    std::uint32_t hash = 2166136261u;  // offset_basis
    for (unsigned char c : s) {
        hash ^= c;
        hash *= 16777619u;  // FNV_Prime
    }
    return hash;
}
```

```terminal
$ ./primer_09_hash_fn 3
== FNV-1a (32 bit) ==
fnv1a("a") = 3826002220  % 7 = 5
fnv1a("b") = 3876335077  % 7 = 6
fnv1a("hello") = 1335831723  % 7 = 2
fnv1a("olleh") = 2266170555  % 7 = 5
```

For the same batch of strings, FNV-1a's values don't agree with `std::hash`'s: "a" is 4993892634952068459 under `std::hash` and 3826002220 under FNV-1a. That's normal — the standard already allows implementations to differ. Both modulo-7 results are valid indices; which slot it lands in doesn't matter, as long as it spreads. So don't plan to reuse a hash value across compilers or processes either; switching to another algorithm is entirely compliant. Cryptographic hashes are a different topic — the properties they pursue are not the spreading and speed wanted here. This article stops there.

## What If Two Keys Squeeze into the Same Slot

We saw it in experiment 2: even modulo 101, 10 keys still land at the same index. With only so many slots, collisions are inevitable. We'll look at two ways to handle them in [Collisions: Chaining and Open Addressing](10-hash-collision.md). The article after that, [Load Factor and Rehash](11-load-factor-and-rehash.md), covers the load factor and when the table grows.

If you missed the previous article, [deque's Chunked Layout](08-deque-blocks.md), it shows how to locate an element by index in two arithmetic steps.

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="cppreference.com"
    title="std::hash"
    publisher="cppreference.com"
    chapter="List of specializations. The Notes cover the same-input, same-result guarantee within a single program execution, identity hashing in some implementations, and why these hashes aren't for cryptographic use."
    url="https://en.cppreference.com/w/cpp/utility/hash"
  />
  <ReferenceItem
    :id="2"
    author="Landon Curt Noll"
    title="FNV Hash"
    publisher="isthe.com"
    url="https://www.isthe.com/chongo/tech/comp/fnv/"
  />
  <ReferenceItem
    :id="3"
    author="IETF"
    title="draft-eastlake-fnv-21, The FNV Non-Cryptographic Hash Algorithm"
    publisher="IETF"
    :year="2024"
    chapter="Internet-Draft, January 7, 2024. FNV-1a pseudocode, 32-bit offset_basis 2166136261 (0x811C9DC5) and FNV_Prime 16777619 (0x01000193)"
    url="https://www.ietf.org/archive/id/draft-eastlake-fnv-21.txt"
  />
</ReferenceCard>
