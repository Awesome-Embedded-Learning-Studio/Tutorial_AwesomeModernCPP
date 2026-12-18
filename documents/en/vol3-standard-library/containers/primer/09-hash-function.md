---
title: "Hash Functions: Turning a Key into an Index"
description: "Part 9 of the data structures primer. std::hash turns a key — an integer, a string, or any type — into a size_t; libstdc++ returns integers unchanged (the macro is at lines 118–125 of functional_hash.h, the int specialization at line 157), and the value is reduced modulo the bucket count into the index range. Measured on this machine, libstdc++'s default policy picks bucket counts from a sequence of primes (starting at 13, 29, 59, 127): 1000 multiples of 100 all land at index 0 modulo 100, while modulo 101 they fill all 101 indices; we compare a hand-written 32-bit FNV-1a against std::hash<std::string>. Every output comes from an actual run with g++ 16.2.1 on this machine."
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
  source_hash: c4fbbdeed77ecc088d5169e7cff5e82ca1372071a954749ce6aa1f4a594feb97
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 3178
---

# Hash Functions: Turning a Key into an Index

The previous article ended with an idea we left hanging: deque computes its index with two steps, division and remainder, so it already jumps straight to it. Could we go further and save even the subscript you write by hand, letting the key compute its own position? The previous articles laid out two old roads: vector and deque jump straight via subscripts, while a linked list walks along holding a key and comparing. A hash table takes jumping one step further: you don't even supply a subscript; the key computes its own position. Pair it with a hash function: the function takes the key and returns an integer, the table takes that integer modulo the total number of slots N to get a slot number, and a lookup is left with one computation plus the old array method of accessing the slot.

![A key's full journey from hash function to slot](./asset/09-hash-function/key-to-bucket.drawio)

How collisions are resolved and how the table grows are for the next two articles; this article covers only the hash function itself.

## The Standard Library Has a Ready-Made Hash Function

The interface is surprisingly small. `std::hash` is a class template, and the standard library provides specializations for common types. cppreference's std::hash page lists all cv-unqualified arithmetic types, enum types, pointers, `std::nullptr_t`, plus a batch of library types such as `std::string` and `std::string_view`. Each specialization is a function object: construct one, call it with a key, and the return value is `size_t`. In our experiments we write it the same way: `std::hash<int>{}(17)`.

One thing you must remember. The standard guarantees only that within a single execution of the program, the same key gives the same hash value. cppreference's Notes state that a hash function, beyond satisfying the Hash requirements, need not meet any other quality criteria: some implementations simply use the identity mapping for integers, some libraries salt their hashes to defend against hash denial-of-service attacks, and no consistency is guaranteed across implementations or processes. So use a hash value right after computing it; don't write it to a file, don't store it in a database as data.

We run experiment 1 with g++ 16.2.1 (`-std=c++23 -O2`); the full program is at `code/examples/vol3/primer_09_hash_fn.cpp`:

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
  description="Run it online and it prints the three experiments in order. An integer key hashing to itself is this machine's libstdc++ implementation choice; bucket counts 13, 29, 59, 127 are all prime, and the modulo-100 versus modulo-101 comparison is right there on screen."
  allow-run
/>

Let's read through the output line by line. An integer key hashes to exactly its own value — 0 gives 0, 17 gives 17. Strings are a completely different matter: "hello" gives 2762169579135187400, and reversing the letters to "olleh" jumps the value to 7066071907862712611. The last column's modulo-7 results differ too.

Integers get the returned-as-is treatment, and the source is in libstdc++'s header. Open `/usr/include/c++/16/bits/functional_hash.h`; at lines 118–125 there's a macro:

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

Now look at line 157, where it generates the specialization for `int`; the body of `operator()` is one statement, `return static_cast<size_t>(__val)` — whatever goes in comes back. Identity is a deliberate division of labor; cppreference's Notes also mention that some implementations use identity hashing: the hash function's only job is turning the key into `size_t`, while how to squeeze the index into the slot range is the hash table's own business. How far the table goes in that business is what the next section shows.

## Modulo: Squeezing a Large Integer into the Index Range

Hash values are often ten-digit integers, but the table has only N slots. The most common way to compress is modulo N, giving a result in 0 through N−1. The last column of the output above computed with 7 as the modulus. When you do it yourself, the modulus is the table's bucket count — the slots in the table are what the standard library calls buckets, and their number is asked via `bucket_count()`.

The bucket count isn't chosen arbitrarily. In the second half of experiment 1, we insert into a `std::unordered_map<int, int>` at element counts of 1, 2, 3, 5, 8, 13, 21, 34, 55, 89, printing `bucket_count()` after each batch. 13 buckets hold up to 13 elements; at 21 elements it switches to 29, then later 59 and 127. 13, 29, 59, 127 are all prime, and each is roughly double the previous one. We should say that prime bucket counts are libstdc++'s choice under its default policy on this machine; the standard doesn't specify how bucket counts are chosen, and other standard library implementations have other policies.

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

Let's collect the criteria for a good hash function from the experiments. It spreads: however obvious the key's pattern, after compression into slots they should go to their own slots as much as possible. It computes fast: every lookup runs it once; if it's slow, the whole table's lookups slow down with it. The identity mapping for integers computes extremely fast, and the table picks a prime modulus to cover spreading; strings have no ready integer, so they really must be mixed — read on.

## What About Strings: Hand-Writing an FNV-1a

The hash libstdc++ prepares for strings leaves only an interface in the header. `_Hash_impl::hash` at lines 213–218 of `functional_hash.h` calls `_Hash_bytes` with default seed `0xc70f6907`; it's declared at line 49 of `bits/hash_bytes.h`, and the function body hides in the library binary — we won't guess what algorithm it actually uses. What's interesting is that the same file, lines 231–238, has an `_Fnv_hash_impl`, whose comment says "similar to FNV-1a", with default seed 2166136261; the byte-by-byte XOR-then-multiply-by-prime approach does have a place in implementations.

FNV-1a itself is surprisingly short. The IETF draft draft-eastlake-fnv gives the procedure: use offset_basis as the initial value, XOR each byte into the hash, then multiply by FNV_Prime; for the 32-bit version the basis is 2166136261 and the prime is 16777619. Writing it as specified takes about ten lines:

```cpp
// 32 位 FNV-1a，常数出自 IETF draft-eastlake-fnv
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

## What If Two Keys Squeeze into the Same Slot?

Experiment 2 already supplied the evidence: modulo 101 there are still 10 keys landing at the same index. There are only so many slots, and collisions are the unavoidable norm. There are two families of approaches to collisions; we unfold them in [Collisions: Chaining and Open Addressing](10-hash-collision.md), and the load factor and rehash rhythm are the business of its follow-up [Load Factor and Rehash](11-load-factor-and-rehash.md).

## Reference Resources

- [cppreference: std::hash](https://en.cppreference.com/w/cpp/utility/hash): the list of specializations; in Notes, that a hash function need only give the same result for the same input within one program execution, that some implementations use identity hashing, and the note that it's not for cryptographic use
- [IETF: draft-eastlake-fnv](https://www.ietf.org/archive/id/draft-eastlake-fnv-21.txt): FNV-1a pseudocode, 32-bit offset_basis 2166136261 (0x811C9DC5) and FNV_Prime 16777619 (0x01000193)
- [FNV author Landon Curt Noll's FNV page](https://www.isthe.com/chongo/tech/comp/fnv/)
- This volume's [deque's Chunked Layout](08-deque-blocks.md): the previous article, subscript lookup by two steps of arithmetic
- Next: [Collisions: Chaining and Open Addressing](10-hash-collision.md): the two families of chaining and open addressing
- After that: [Load Factor and Rehash](11-load-factor-and-rehash.md): load factor and the rehash rhythm
