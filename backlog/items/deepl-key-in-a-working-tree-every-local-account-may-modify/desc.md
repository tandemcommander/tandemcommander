---
title: DeepL key lies in the working tree, which every local account may modify
type: improvement
status: open
severity: 5
area: tooling
source: analysis:2026_12_13
who: both
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# DeepL key lies in the working tree, which every local account may modify

## Problem

`tools/translate/deepl.py` reads the key only from `REPO_ROOT/temp/deepl_key.txt`. The file - and
the whole working tree, including `.git\hooks` and the build and signing scripts - inherits
`Authenticated Users:(M)` from `D:\`. Another enabled local account exists on the machine, so it
can read the key and plant code that the maintainer then runs and signs.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-029 (the verification found the wider ACL)

Verified 2026-12-13: `tools/translate/deepl.py:66-76` `load_key`; `.gitignore:1` (`/temp`, never
committed per `git log --all`); `icacls` on `temp/deepl_key.txt`, the repository root,
`D:\Projects` and `D:\` (the key value was not read and is not recorded anywhere).

## Expected

Agent: `load_key` honours `DEEPL_AUTH_KEY` and a per-user file outside the tree (for example under
`%LOCALAPPDATA%`), with a clear message; the docs name the new place. Person: remove the inherited
`Authenticated Users:(M)` on `D:\Projects` (owner + SYSTEM + Administrators), move the key,
consider rotating it.

## Notes

Severity 5: another user on a shared machine and a path to a signed bad build through hooks or
scripts; 3 if the second account is trusted. Never print the key in any record.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
