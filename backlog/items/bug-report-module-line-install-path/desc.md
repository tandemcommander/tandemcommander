---
title: Bug report's module line from an install folder outside the code page
type: bug
status: rejected
severity: 2
area: encoding
source: leftover:171
who: agent
created: 2026-10-14
updated: 2026-12-20
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: merged into moving-with-permissions-reads-them-by-a-code-page-call to save runs - one run does the work of both; maintainer 2026-12-20
---

# Bug report's module line from an install folder outside the code page

## Problem

The last core site of the install-path chain (170-172): the bug report's module line (`bugreprt.cpp`) still takes the program's path with the code-page `GetModuleFileName`, a code-page form of the path (A API into `buf`, up to 1000 bytes), so from an install folder outside the code page the line does not carry the real path.

## Evidence

Migrated from specs/NEXT-WORK.md §A item 19 (L409) (at 7993914c). specs/171-install-path-rest/fix-log.md *Left (NEXT-WORK)*; specs/170-install-path-unicode/fix-log.md. At 7993914c: `src/bugreprt.cpp` ~1720 `GetModuleFileName(HInstance, buf + strlen(buf), 1000)`. Measure with `specs/170-install-path-unicode/probe/install_path_probe.ps1`.

## Expected

The bug report names the module path in UTF-8 from any install folder (`SalGetModuleDirU8` / `SAL_MODULE_PATH_U8` of 170).

## Notes

The effect is on a report text only; check first what the report does with the line (shown, saved, sent).

2026-12-20: the place is `src/bugreprt.cpp:1720` at f48b4167. `src/salamdr1.cpp:4650` reads the program's path the same way and then does not register the Explorer extension from such a folder; fix both here, before `forbid-code-page-windows-file-calls-in-the-core`.

## Log

- 2026-10-17 — migrated from specs/NEXT-WORK.md §A (code work) (feature 242)
- 2026-12-20 — extended after the check of the fork comparison, 2026-12-20
- 2026-12-20 — moved to Rejected: merged into moving-with-permissions-reads-them-by-a-code-page-call to save runs - one run does the work of both; maintainer 2026-12-20
