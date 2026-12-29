---
title: "Universal Hashing and Hash DoS"
description: "Part 25 of the data structures primer. A hash table's average O(1) assumes the hash function spreads keys out; once a deterministic hash is public, an attacker can build a batch of keys that land in the same bucket offline and drag the average case into the worst case. The universal hash family h_{a,b}(x) = ((ax+b) mod p) mod m has collision probability at most 1/m; in an exhaustive experiment p=1009 and m=101 give 0.00892, below 0.00990, and the other experiment compares the number of comparisons in a chained table for a weak hash and FNV-1a."
chapter: 7
order: 25
tags:
  - host
  - cpp-modern
  - 容器
  - 基础
  - 入门
  - beginner
difficulty: beginner
platform: host
reading_time_minutes: 9
prerequisites:
  - "Collisions: Chaining and Open Addressing"
  - "Load Factor and Rehash"
related:
  - "Cuckoo Hashing"
  - "Why Python Dictionaries Got Smaller"
cpp_standard: [11]
current_status:
  title: Polishing in progress
  detail: This is an early LLM-written draft, published to gather feedback
  variant: polishing
translation:
  source: documents/vol3-standard-library/containers/primer/25-universal-hashing-and-dos.md
  source_hash: 128aa5b9583c24c5a9dfe98bc72ab6190485a512b9be8cac2c6dc3d08948af74
  translated_at: '2026-12-29T06:35:06+00:00'
  engine: anthropic
  token_count: 2113
---

# Universal Hashing and Hash DoS

[Collisions: Chaining and Open Addressing](10-hash-collision.md) and [Load Factor and Rehash](11-load-factor-and-rehash.md) talked about hash tables in terms of the average case: keys spread evenly into buckets, each chain has constant average length, and a lookup takes a constant number of steps. The premise is hidden inside the hash function: it has to spread the input out. Being able to use that average today rests on an unspoken assumption, namely that the input wasn't prepared specifically against the hash function you chose. This article puts the assumption on the table, then looks at what happens when someone deliberately violates it.

## The weak point of deterministic hashing

Most languages use a fixed algorithm for hashing strings, with public source, so anyone can compute the bucket number for any key. An attacker who knows the hash function in your program builds a batch of colliding keys offline, then feeds them in as ordinary input. On the defender's side, each chain used to average one or two entries; now they all crowd into one bucket and lookup degrades from a constant number of steps to walking the entire chain. The cost of inserting a batch of keys climbs from linear to quadratic, and with enough requests the CPU burns its time walking chains.

Let's measure it on a chained table, swapping in two hash functions for the experiment. The weak hash only looks at string length, the cheapest thing to construct, and padding keys to the same length makes them all land in one bucket. The good hash mixes bytes with FNV-1a, spreading the same keys over 4096 buckets. On insertion, each existing chain is walked and every node on it compared against the key, so the comparison count directly measures how far the average case has broken down:

```terminal
$ g++ -std=c++23 -O2 code/examples/vol3/primer_25_universal_hash.cpp -o /tmp/primer_25_universal_hash && /tmp/primer_25_universal_hash
== 实验一：通用哈希族的同桶概率 ==
  x=1 y=2 同桶 9072/1017072 = 0.00892，1/m = 0.00990
  x=17 y=901 同桶 9072/1017072 = 0.00892，1/m = 0.00990
  x=0 y=1008 同桶 9072/1017072 = 0.00892，1/m = 0.00990

== 实验二：弱哈希与好哈希的链式查找 ==
  n= 2000 弱哈希(按长度)：比较 1999000 次
  n= 2000 好哈希(FNV-1a)：比较 550 次
  n= 4000 弱哈希(按长度)：比较 7998000 次
  n= 4000 好哈希(FNV-1a)：比较 1990 次
  n= 8000 弱哈希(按长度)：比较 31996000 次
  n= 8000 好哈希(FNV-1a)：比较 6912 次
```

Let's read experiment 2. The weak hash's three comparison counts are n(n−1)/2, respectively; at n=8000 that's 31996000, since the whole chain has to be walked before the lookup is done. The good hash's three counts rise by only a few thousand as n grows; the three thousand-odd nodes spread over 4096 buckets average less than one node per chain. Both sides insert in exactly the same order; the only difference is which buckets the hash outputs land in. What an attacker has to do is search offline for a batch of inputs that land in the same bucket against the hash function our program uses, then send them in over network requests.

<StructureTrace kind="chains" />

## The universal hash family of Carter and Wegman

Can we switch to a different set of hash functions so that no matter how the attacker picks inputs, they can't guarantee a collision rate? Carter and Wegman published a paper in 1979 titled Universal Classes of Hash Functions <RefLink :id="1" preview="Carter, Wegman, Universal Classes of Hash Functions, 1979" />, which gives a construction. Take a prime p larger than the key range, then a bucket count m, and pick one function at random from the family below:

```text
h_{a,b}(x) = ((a * x + b) mod p) mod m，a 从 1 到 p-1，b 从 0 到 p-1
```

For any pair of distinct keys x and y, after picking a and b at random, the probability that h(x) equals h(y) is at most 1/m. This property is called universality: the collision probability has an upper bound that doesn't depend on which keys the attacker picked. In experiment 1 we set p=1009 and m=101 and exhaustively enumerated all combinations of a and b. The fraction of x and y landing in the same bucket is 0.00892, a little below 1/m = 0.00990. Three different pairs x, y give the same result because the fraction depends only on p, m, and whether the pair of keys is equal.

Wiring the hash family to randomization gives the hash table a provable average case. The attacker can't see the a and b chosen randomly for this run; the distribution of their offline batch of keys over buckets is indistinguishable from random input. The cost is that the parameters get picked again at every process start, and the bucket number of each key changes with the run, so serializing bucket numbers or sharing them across processes no longer works.

## From algorithmic complexity to denial of service

Crosby and Wallach reported the algorithmic complexity attack at USENIX Security in 2003 <RefLink :id="2" preview="Crosby, Wallach, Denial of Service via Algorithmic Complexity Attacks, 2003" />; let's look at how it turns a theoretical difference into a low-bandwidth denial-of-service tool. The attacker doesn't need to saturate bandwidth, just to make the server burn CPU on hash table collision chains. The paper's abstract is direct: these attacks exploit the gap between average and worst case, and modern universal hashing techniques can compare in performance with common hash functions while offering provable protection against such attacks.

The industry's response landed on randomization. Starting with 3.4, Python replaced the default hash for strings and bytes with SipHash per PEP 456 <RefLink :id="3" preview="Python Software Foundation, PEP 456" />; the hash carries a random seed, which can be specified or disabled through the environment variable `PYTHONHASHSEED` <RefLink :id="4" preview="Python Software Foundation, PYTHONHASHSEED" />. SipHash was proposed by Aumasson and Bernstein in 2012 <RefLink :id="5" preview="Aumasson, Bernstein, SipHash: a fast short-input PRF, 2012" />; its target use cases explicitly include network traffic authentication and hash table lookups resistant to hash flooding, and it's faster on short inputs than universal-hashing-based MACs. When we use a keyed hash, the key has to stay secret; if the key leaks, the randomness leaks with it.

The limits of randomization also need stating. It keeps the attacker from guessing this run's bucket distribution, which raises the cost of misbehavior to "recompute every time"; it doesn't make collisions themselves disappear. If the adversary your program faces can probe response times repeatedly, or the hash parameters are public, switch to a cryptographic hash protected by a fixed key. The universal hash family provides the proof of the probability bound, and keyed hashing handles actual use; the two coordinate.

## What comes next

Now that the collision probability is guaranteed, the hash table's own load limit is still there. Once an open-addressing table fills up, a key that can't find a free slot needs another place, and moving it can trigger new collisions. The next article, [Cuckoo Hashing](26-cuckoo-hashing.md), looks at how each key gets two candidate positions, how insertion kicks others out to fill the table more fully, and how lookup only checks two positions.

<OnlineCompilerDemo
  title="Collision probability of a universal hash family vs. chained lookup with a weak hash"
  source-path="code/examples/vol3/primer_25_universal_hash.cpp"
  description="The first part exhaustively enumerates every parameter of the universal hash family at p=1009, m=101 and measures the fraction that land in the same bucket. The second part compares the chained comparison counts of the weak hash and FNV-1a on the same batch of same-length keys."
  allow-run
/>

<ReferenceCard title="References">
  <ReferenceItem
    :id="1"
    author="Carter, Wegman"
    title="Universal Classes of Hash Functions"
    publisher="Journal of Computer and System Sciences"
    :year="1979"
    chapter="18(2):143–154"
    url="https://doi.org/10.1016/0022-0000(79)90044-8"
  />
  <ReferenceItem
    :id="2"
    author="Crosby, Wallach"
    title="Denial of Service via Algorithmic Complexity Attacks"
    publisher="USENIX Security"
    :year="2003"
    url="https://www.usenix.org/legacy/events/sec03/tech/full_papers/crosby/crosby.pdf"
  />
  <ReferenceItem
    :id="3"
    author="Python Software Foundation"
    title="PEP 456: Secure and interchangeable hash algorithm"
    publisher="Python Software Foundation"
    url="https://peps.python.org/pep-0456/"
  />
  <ReferenceItem
    :id="4"
    author="Python Software Foundation"
    title="PYTHONHASHSEED"
    publisher="Python Software Foundation"
    url="https://docs.python.org/3/using/cmdline.html#envvar-PYTHONHASHSEED"
  />
  <ReferenceItem
    :id="5"
    author="Aumasson, Bernstein"
    title="SipHash: a fast short-input PRF"
    publisher="ePrint 2012/351"
    :year="2012"
    url="https://eprint.iacr.org/2012/351"
  />
</ReferenceCard>
