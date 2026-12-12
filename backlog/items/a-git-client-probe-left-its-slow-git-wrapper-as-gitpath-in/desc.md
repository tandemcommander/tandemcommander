---
title: A Git Client probe left its slow-git wrapper as GitPath in the real configuration
type: bug
status: new
severity: 6
area: tooling
source: review:466
who: both
created: 2026-12-12
updated: 2026-12-12
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# A Git Client probe left its slow-git wrapper as GitPath in the real configuration

## Problem

The maintainer's real configuration holds the Git Client option `GitPath` =
`C:\tc455_probe\bin\git.exe` - the slow-git wrapper of the 455 audit probes, not a Git the
maintainer chose. Every Git Client started by the maintainer (also the installed program, which
shares the registry key) runs Git through that test wrapper: when the wrapper's control file asks
it to, it delays or changes commands, and when `C:\tc455_probe` is removed, the Git Client cannot
find Git at all. A probe changed the real setting and it was not restored (or a run was cut off
before its restore).

## Evidence

- Found by the review of feature 466 (2026-12-12): `reg query "HKCU\Software\Tandem
  Commander\Settings\Plugins Configuration\GITCLIENT\Options"` outside any probe run showed
  `GitPath REG_SZ C:\tc455_probe\bin\git.exe`; the file exists (7168 bytes, 2026-12-07).
- The 455 probes set it on purpose: `specs/455-git-client-audit/probe/probe455_a.ps1` ...
  `probe455_f.ps1` call `Set-GcOptions @{ ... } @{ GitPath = (Join-Path $BinDir 'git.exe') }`;
  `probe455_lib.ps1` documents the wrapper as "the plug-in's Git path override". The same calls set
  `RestoreTabs = 0`, `BackgroundFetch`, `QuickSync`, `ConfirmHarmless` - the maintainer's values of
  these may be leftovers too.
- The 449 probe I1 measured `HISTORY-TIME` 1.66 s against its 1 s limit in 466's runs while this
  value was in place; feature 466 now removes `GitPath` for the duration of a 449 probe
  (`Set-GcProbeEnv` in `specs/449-git-client-plugin/probe/gc_probe_lib.ps1`), but the real key still
  holds it - the agent does not change the maintainer's own settings.

## Expected

- Person: remove the value `GitPath` (and check `RestoreTabs`, `BackgroundFetch`, `QuickSync`,
  `ConfirmHarmless` are what you want) in Git Client options or with `reg delete "HKCU\Software\Tandem
  Commander\Settings\Plugins Configuration\GITCLIENT\Options" /v GitPath` while no Tandem Commander
  runs.
- Agent: find how the value escaped the 455 probes' backup and restore (a restore that misses the
  `Plugins Configuration` subtree, a run cut off, or a plug-in writing its options at exit after the
  restore) and make the restore cover it, with a negative control; check the other probes that set
  plug-in options the same way.

## Log

- 2026-12-12 — created (source review:466)
