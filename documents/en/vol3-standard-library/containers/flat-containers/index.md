---
title: "flat containers: the standard library's flat_map and flat_set"
sidebar_order: 11
translation:
  source: documents/vol3-standard-library/containers/flat-containers/index.md
  source_hash: 5404ebd361f88ccb5e9db010afb007aef50a9c6e553c0ef7dce4f738e41e8237
  translated_at: '2026-12-29T06:41:33+00:00'
  engine: anthropic
  token_count: 557
---

# flat containers: the standard library's flat_map and flat_set

C++23 added four ordered associative containers to the standard library, and they lay their data out in contiguous arrays: `flat_map`, `flat_set`, `flat_multimap`, and `flat_multiset`. Because the data sits next to each other, lookup can use binary search. The price is that insertion and deletion have to move elements around, and iterators go invalid just like `vector`'s. [New Standard Containers](../10-new-containers-cpp23-26) gives them only a one-section overview; here we take the standard library version apart in its own series.

Half of this series is about how to use these containers, and half is about why they turned out this way. Where did they come from? Why are lookups fast but insertions and deletions slow? Why do keys and values live in separate arrays, and why are the containers built as adaptors? The revision histories of P0429 and P1222 answer most of these questions. We'll read the proposals alongside our measurements.

Volume 9 has a separate series that walks through the source of Chromium's flat_map to show how another project implemented it. Here we cover the standard library's own flat_map. You can read the two series side by side.

## Test environment

We ran all the programs in this series and collected their output with the same setup: g++ 16.2.1 and libstdc++, compiled with `-std=c++23` and, for benchmarks, `-O2` as well. In the articles we name the implementation only when the result depends on it, as in “this won't compile with libstdc++.” Rather than repeat the compiler version and flags in every article, we've listed them here so you can reproduce the results.

<ChapterNav variant="sub">
  <ChapterLink href="01-history-of-flat-containers">The history of flat containers</ChapterLink>
  <ChapterLink href="02-why-flat-containers">Why flat containers exist</ChapterLink>
  <ChapterLink href="03-why-lookup-is-fast">Why lookup is fast</ChapterLink>
  <ChapterLink href="04-why-insert-is-slow">Why insertion and deletion are slow</ChapterLink>
  <ChapterLink href="05-four-flat-containers-usage">How to use flat containers: flat_map, flat_set, and the multi versions</ChapterLink>
  <ChapterLink href="06-why-keys-values-split">Why keys and values live in two arrays</ChapterLink>
  <ChapterLink href="07-flat-map-vs-map-differences">Where flat_map differs from map</ChapterLink>
  <ChapterLink href="08-why-container-adaptor">Why they're built as adaptors</ChapterLink>
  <ChapterLink href="09-custom-underlying-container">Changing flat containers' underlying container</ChapterLink>
</ChapterNav>
