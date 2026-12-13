---
title: Establish the licence of the Info-ZIP derived Reduce decoder and deflate code of the ZIP plugin
type: decision
status: open
severity: 6
area: archives
source: review:456
who: person
created: 2026-12-07
updated: 2026-12-13
verified: -
effort: ?
feature: -
related: []
depends-on: []
reason: -
---

# Establish the licence of the Info-ZIP derived Reduce decoder and deflate code of the ZIP plugin

## Problem

The ZIP plugin (`zip=on`, shipped in both packages) compiles code derived from Info-ZIP's UnZip and
Zip whose original licence headers were removed before the code reached Open Salamander:
`unreduce.cpp` (the decoder of "reduced" members, after Samuel H. Smith's algorithm), `inflate.cpp`
(Mark Adler's inflate.c, version c16b of 1998), and `deflate.cpp`, `trees.cpp`, `bits.cpp` (Zip's
deflate compressor). Only `explode.cpp` names the Info-ZIP license; `unshrink.cpp` (1.21, 1995) refers to UnZip 5.20's copying terms - its licence is not established
either. Two historical licences would not allow shipping the code in
a GPL program: UnZip's `unreduce.c` carried Samuel H. Smith's terms until Info-ZIP relicensed it
("Do not use any of this in a commercial product", "you must distribute source code", "do not
distribute modified versions without my permission"), and Zip 2.x before 2.3 carried "not sold for
profit". Feature 456 names the code and the Info-ZIP license in `doc/third_party.txt` and says that
Info-ZIP distributes the current versions of these files under that licence, but which version this
code was taken from - and so which licence applies - is not established.

## Evidence

- `src/plugins/zip/vcxproj/zip.vcxproj` compiles `bits.cpp`, `deflate.cpp`, `inflate.cpp`,
  `trees.cpp`, `unreduce.cpp` of `src/plugins/zip/` (at 77c22baa).
- `src/plugins/zip/unreduce.cpp:16` "modified by Lukas in February 2000", then the UnZip header
  "unreduce.c ... The Reducing algorithm ..." without a copyright or licence line; `L_table`,
  `D_shift`, `B_table`, `LoadFollowers` as in UnZip.
- `src/plugins/zip/inflate.cpp:16-21` "inflate.c -- modified by Lucas Cerman version 1.0b, August
  1999, based on file inflate.c distributed with infozip, writen by Mark Adler version c16b, 29
  March 1998".
- `src/plugins/zip/trees.cpp` and `deflate.cpp` (`deflate.cpp:362` "not yet supported in gzip"):
  Zip's trees.c / deflate.c with the headers removed.
- `src/plugins/zip/explode.cpp:30-35` names "Copyright (c) 1990-2002 Info-ZIP" and the Info-ZIP
  license, version 2000-Apr-09 or later - so the code was taken in 2000-2002.
- Review of feature 456 (`specs/456-third-party-notices/fix-log.md`, *Review*): MUST 4 and the risk
  it reported.

## Expected

The maintainer knows which licence each of these files is under and keeps, replaces or drops it;
`doc/third_party.txt` states it.

## Question

How should the ZIP plugin's Info-ZIP derived code whose licence is not established be handled?

## Options

- **A - establish the origin and keep it.** Compare the files with the UnZip 5.4x / Zip 2.3 sources
  of 1999-2002 (Info-ZIP's archive keeps them): if they came from releases under the Info-ZIP
  license (UnZip of that time built `unreduce.c` only without `COPYRIGHT_CLEAN`; check which
  applies), record it and keep the code. Research only; the outcome may still be B or C.
- **B - replace the code** with the current Info-ZIP versions (UnZip 6.0 `unreduce.c`,
  `inflate.c`; Zip 3.0 `deflate.c`, `trees.c`), whose licence is the Info-ZIP license: a code change
  of the plugin's codecs with tests on archives of each method.
- **C - drop the Reduce decoder** ("reduced" members, methods 2-5, last written by PKZIP 0.9 in
  1989) and resolve deflate by A or B: an archive with reduced members then reports an unsupported
  method.

## Recommendation

A first (a few hours of comparison, no code change); B for any file whose origin is not clear; C for
the Reduce decoder if its origin stays unclear, as almost no archive uses it.

## Log

- 2026-12-07 — created (source review:456)
- 2026-12-07 — related item the-third-party-notice-points-at-licence-texts-that-neither done in feature 456
- 2026-12-13 — moved to Decisions for the maintainer
