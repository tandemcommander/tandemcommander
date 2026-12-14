---
title: TAR: the RPM viewer leaks its header buffers when the signature padding is cut off
type: bug
status: new
severity: 2
area: archives
source: review:488
who: agent
created: 2026-12-14
updated: 2026-12-14
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# TAR: the RPM viewer leaks its header buffers when the signature padding is cut off

## Problem

F3 on an `.rpm` whose file ends inside the padding after the signature header leaks the index and data
buffers of that header (`Index`, `SectionData`) - a small leak per viewed damaged package, no wrong
output (the box "Error reading archive file:" is shown as before).

## Evidence

Review 3 of feature 488 (NOTE N4, `specs/488-rpm-cpio-bounds/fix-log.md` section *Review*), by reading at
a91ee522: `src/plugins/tar/rpm/rpmview.cpp:1019` `CRPM::RPMReadSignature` - after `RPMReadHeader`
allocated `Index` / `SectionData` (viewer path, `fContents != NULL`), a failed
`FReadBlock(8 - SectionSize % 8)` returns FALSE without `delete[]`; the buffers are freed only after
printing (`:1033`). Pre-existing (not changed by 488).

## Expected

The padding failure frees `Index` and `SectionData` (viewer path) before returning, as `RPMReadHeader`'s own
failure paths do. A probe row of `specs/488-rpm-cpio-bounds/probe/rpm488_probe.ps1` style (a package cut
1-7 bytes after the signature section) shows the box and no leak (Debug CRT leak report).

## Notes

Severity 2: a memory leak on a damaged file, no data or output affected. Found by review 3 of 488 (only
severity 1-3 findings in that round: recorded here instead of fixed, maintainer rule 2026-12-08).

## Log

- 2026-12-14 — created (source review:488)
