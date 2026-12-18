---
title: "flat containers: the standard library's flat_map and flat_set"
sidebar_order: 11
translation:
  source: documents/vol3-standard-library/containers/flat-containers/index.md
  source_hash: 0b1d53bfbee0770ad83404ac0cc952c94fbdc85f46953d82f12c37ac4430c9b3
  translated_at: '2026-12-18T08:40:00+00:00'
  engine: deepseek-flash
  token_count: 636
---

# flat containers: the standard library's flat_map and flat_set

C++23 added four ordered associative containers to the standard library, and they lay their data out in contiguous arrays: `flat_map`, `flat_set`, `flat_multimap`, and `flat_multiset`. Because the data sits next to each other, lookup can use binary search. The price is that insertion and deletion have to move elements around, and iterators go invalid just like `vector`'s. [New Standard Containers](../10-new-containers-cpp23-26) gives them only a one-section overview; here we take the standard library version apart in its own series.

Half of this series is about how to use them, and half is about why they turned out this way. Where they came from, why lookup is fast, why insertion and deletion are slow, why keys and values live in separate arrays, and why they're built as adaptors — the answers to most of these are written in the revision history of proposals P0429 and P1222, and we read them against the original documents and measurements on this machine.

Volume 9 has a separate series that reads Chromium's `flat_map` source and covers how someone else implemented it. What we're covering here is the standard library's own `flat_map`; you can read the two side by side.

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
