---
title: Undelete: the file progress stops short of 100% when a stream is skipped
type: bug
status: new
severity: 1
area: other-plugins
source: review:491
who: agent
created: 2026-12-15
updated: 2026-12-15
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Undelete: the file progress stops short of 100% when a stream is skipped

## Problem

When Undelete skips a stream of a deleted file whose name cannot be used (feature 491: Skip / Skip all
in the "name of this stream is not valid" box), the copy dialog's bar of the current file never reaches
100%: the file's total still counts the skipped stream's size. The total bar is right. Cosmetic.

## Evidence

Review 2 of feature 491 (NOTE N3), read at c1d5bbea: `src/plugins/undelete/fs2.cpp` `CopyFile` -
`FileTotal = GetFileSize(record, NULL) + 1` counts every stream; the skip adds the stream's size only to
`TotalProgress` (the collection loop of feature 491), never to `FileProgress`. Not driven: the probe does
not read the progress bars.

## Expected

The current file's bar reaches 100% when its kept streams are copied (for example `FileTotal` reduced by
the skipped streams' sizes, or `FileProgress` advanced by them).

## Notes

Severity 1: the bar of one file; nothing is lost or written wrongly.

## Log

- 2026-12-15 — created (source review:491)
