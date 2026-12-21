---
title: The plug-in code-page call check misses items of nested imports and a split push/pop
type: tech-debt
status: new
severity: 2
area: encoding
source: review:521
who: agent
created: 2026-12-21
updated: 2026-12-21
verified: -
effort: S
feature: -
related: [the-code-page-call-guard-of-the-core-has-small-gaps-left-by]
depends-on: []
reason: -
---

# The plug-in code-page call check misses items of nested imports and a split push/pop

## Problem

Feature 521 made a code-page Windows file call an error (C4995) in the shipped plug-ins, their
helpers and the shell extension; `tools/check_cp_calls.py` guards what the compiler cannot see. Its
fifth refute-first review found no defect, only ways a future change could switch the guard off
unseen; none is used in the tree today (severity 2: nothing goes wrong now, the check is just less
complete):

1. A compiled item the check never reads: `project_imports` skips an `<Import Project="$(...)">`,
   follows only one level of imports, and `Directory.Build.props` / `.targets` are searched only for
   the switch-off pattern - a `ClCompile` item added there with `NotUsing` and no guard compiles with
   no C4995 and is never scanned.
2. A `#pragma warning(push)` in a header read before the guard plus a bare `#pragma warning(pop)`
   after the guard in a source restores the state before the guard's `#pragma warning(error : 4995)`:
   C4995 becomes a plain warning. Neither line names 4995, so the text scan does not see it. The core
   (feature 520) has the same gap.
3. `pch_header` checks only the first `Create` source of a project; a second precompiled header in a
   project would go unchecked (every guarded project has exactly one today).

## Evidence

Measured at 4ed8fae84 (branch `521-plugin-cp-calls`), review round 5 in
`specs/521-plugin-cp-calls/fix-log.md` (section *Review*):

- 1: in a worktree with its own `OPENSAL_BUILD_DIR`, `checksum.vcxproj` got
  `<Import Project="$(MSBuildThisFileDirectory)extra.props" />`, `extra.props` a
  `<ClCompile Include="$(MSBuildThisFileDirectory)..\neg.cpp"><PrecompiledHeader>NotUsing</PrecompiledHeader></ClCompile>`,
  `neg.cpp` `#include <windows.h>` + `DeleteFileA("x")`: the check printed `OK`, MSBuild Release x64
  linked `checksum.spl` with 0 C4995. The same with the item in a second-level import
  (`checksum.props` -> `extra.props`), in `src/plugins/checksum/vcxproj/Directory.Build.targets` and
  in `src/plugins/checksum/Directory.Build.props`. Code: `tools/check_cp_calls.py` `project_imports`
  (regex `[^"$]+`, one level), `project_files` / `unreadable_items`.
- 2: `#pragma warning(push)` appended to `src/plugins/shared/auxtools.h` (included by Checksum's
  `precomp.h` before the guard) and `#pragma warning(pop)` after `#include "precomp.h"` in
  `checksum.cpp` with a call built by token pasting: the check printed `OK`, the Release build
  succeeded with only `warning C4995: 'DeleteFileA'`. `push, 0` / `push, 1` do not switch the error
  off. Code: `guard_order` looks at the file that includes the guard only.
- 3: `pch_header` returns at the first `Create` source.

## Expected

The check fails closed on each: an `<Import>` of a guarded project or sheet whose path holds `$(`
other than `VCTargetsPath` / `UserRootDir` is a finding; imports are followed recursively;
`unreadable_items` also runs over the `Directory.Build.*` files (any `ClCompile` item with attributes
there is a finding); in every fully scanned file (core and plug-ins) a `pop` closes a `push` of the
same file and no `push` is left open at the end (measured over the tree at 4ed8fae84: 0 hits, so no
false positive); every `Create` source's header is checked. Self-tests for each.

## Notes

Found by the fifth review of feature 521, which had no MUST finding; by the maintainer's rule
(severity 1-3 findings of a review round go to the Inbox) the run closed with these open. Related to
`the-code-page-call-guard-of-the-core-has-small-gaps-left-by` (the core's gaps of feature 520); the
push / pop rule of point 2 covers the core as well, so both could be done together.

## Log

- 2026-12-21 — created (source review:521)
- 2026-12-21 — related item forbid-code-page-windows-file-calls-in-plug-ins done in feature 521
