---
title: Undelete cannot recover deleted files whose names are not one name, not even under a number
type: improvement
status: new
severity: 2
area: other-plugins
source: review:506
who: agent
created: 2026-12-16
updated: 2026-12-16
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Undelete cannot recover deleted files whose names are not one name, not even under a number

## Problem

Feature 506 refuses a deleted file or folder whose name is not one name on Windows (for example `..`, `a\b`, `x:y`): the user gets a box with Skip / Skip all / Cancel and the item is not restored. That is the safe choice, but the item's data can then not be recovered with Undelete at all - not even under a substitute name. Two deleted files both named `..` in one folder are never offered, also not as numbered duplicates. Such names do not occur on a healthy Windows volume (a crafted or damaged image, another operating system's file system), so this is rare.

## Evidence

- Review 2 of feature 506, NOTE 3 (`specs/506-undelete-item-names/fix-log.md`, *Review*).
- `src/plugins/undelete/fs2.cpp`: `CopyFile` / `CopyDir` call `SkipBadItemName` when `SalUndeleteItemNameUsableU8` refuses the name; `CFileList::RenameDuplicateFiles` does not number such names (`renumber[k]`).
- Spec of 506, FR-005 (the conservative choice).

## Expected

The maintainer decides whether an item with such a name may be restored under a substitute name the user types or confirms (for example the damaged-name dialog FAT already uses), always inside the target folder and checked again by the one-name rule; or whether refusing stays.

## Log

- 2026-12-16 — created (source review:506)
