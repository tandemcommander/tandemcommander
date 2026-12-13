---
title: Git Client probes: a failed registry restore goes unnoticed and leaks options into the real key
type: tech-debt
status: open
severity: 4
area: tooling
source: review:466
who: agent
created: 2026-12-12
updated: 2026-12-13
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Git Client probes: a failed registry restore goes unnoticed and leaks options into the real key

## Problem

A run of feature 455's probe `probe455_b.ps1` on 2026-12-07 changed the Git Client options in the
maintainer's real registry key and its restore did not happen, unnoticed for five days: `GitPath`
pointed at the probe's slow-git wrapper `C:\tc455_probe\bin\git.exe`, and `RestoreTabs`,
`BackgroundFetch` and `BackgroundFetchMinutes` held the probe's values. Every Git Client the
maintainer started (also the installed 0.5.0, which shares the key) ran Git through the test
wrapper. Nothing in the probe's result made the failed restore visible. The same blind spot remains
in the 449 probes and in 466's diagnostic scripts: a failed restore is easy to miss in the result.

## Evidence

- Found by the review of feature 466 (2026-12-12), recorded in the closed item
  `a-git-client-probe-left-its-slow-git-wrapper-as-gitpath-in`: outside any probe run
  `HKCU\Software\Tandem Commander\Settings\Plugins Configuration\GITCLIENT\Options` held
  `GitPath` = `C:\tc455_probe\bin\git.exe` (REG_BINARY, UTF-8 bytes), `RestoreTabs 0`,
  `BackgroundFetch 1`, `BackgroundFetchMinutes 0x3c` - exactly `probe455_b.ps1`'s values.
- The 455 probes set them on purpose: `specs/455-git-client-audit/probe/probe455_a.ps1` ...
  `probe455_f.ps1` call `Set-GcOptions @{ ... } @{ GitPath = (Join-Path $BinDir 'git.exe') }`
  (`probe455_lib.ps1`).
- `%TEMP%` held two whole-key exports of 455b runs, `tc455b_reg_57e5ba63....reg` (2026-12-07 08:23,
  `GitPath` empty, `RestoreTabs 1`, `BackgroundFetch 0`, minutes 10 - before the probe values) and
  `tc455b_reg_d4644247....reg` (08:36, already holding the probe values): the second run backed up a
  key the first run had not restored. The maintainer's key was restored from the 08:23 export by
  hand on 2026-12-12 and both exports were deleted (they held stored credentials).
- Review 4 of 466: since 466 the 449 probes I1-I4 keep the backup and count `$fails++` when
  `Restore-Reg` is not identical, but their exit code / `FAIL rows` is `max($fails, FAIL rows)`, so
  with other FAIL rows the restore failure shows only in the `Registry: NOT restored identical - the
  backup is kept` line (`probe_i1.ps1` ... `probe_i4.ps1`, the `finally` and `FAIL rows` lines);
  `specs/466-i2-probe-diff-rows/probe/diag_ctx466.ps1` and `diag_rows466.ps1` always exit 0 (their
  synopsis says "exit code = number of FAIL rows"), and `diag_rows466.ps1` prints `Registry
  restored` after a failure.

## Expected

- Find how the 455b values escaped the backup and restore (a restore that misses the
  `Plugins Configuration` subtree, a run cut off before its `finally`, or the plug-in writing its
  options at exit after the restore) and make the restore of the 455 probes cover it, proven by a
  negative control; check the other probes that set plug-in options the same way.
- A failed restore is unmistakable in every Git Client probe's result: a `REGISTRY` row that fails
  and counts in the exit code of the 449 probes I1-I4, the 455 probes and 466's `diag_*` scripts,
  and no `Registry restored` line after a failed restore.
- A probe that finds the key not as it backed it up at the start of a later run says so (for
  example, `GitPath` pointing into a probe folder) instead of backing up a polluted key.

## Log

- 2026-12-12 — created (source review:466)
- 2026-12-13 — moved to Next
