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
  `GitPath` = `C:\tc455_probe\bin\git.exe` (stored as `REG_BINARY`, the UTF-8 bytes); the file
  exists (7168 bytes, 2026-12-07).
- The 455 probes set it on purpose: `specs/455-git-client-audit/probe/probe455_a.ps1` ...
  `probe455_f.ps1` call `Set-GcOptions @{ ... } @{ GitPath = (Join-Path $BinDir 'git.exe') }`;
  `probe455_lib.ps1` documents the wrapper as "the plug-in's Git path override". The same calls set
  `RestoreTabs = 0`, `BackgroundFetch`, `QuickSync`, `ConfirmHarmless`, `AllowForcePush = 1` and
  `BackgroundFetchMinutes = 60` (`probe455_b.ps1`), `DiffContext = 0` (`probe455_a.ps1`).
- Review 4 of 466 (read-only `reg query`, 2026-12-12) found exactly `probe455_b.ps1`'s values in the
  key: `AllowForcePush 1` (force push enabled - safety-relevant), `BackgroundFetch 1`,
  `BackgroundFetchMinutes 0x3c`, `QuickSync 0`, `ConfirmHarmless 0`, `RestoreTabs 0` - so a 455b run's
  restore, not only `GitPath`, did not happen. `%TEMP%` still holds two whole-key exports of 455b,
  `tc455b_reg_57e5ba63....reg` (706,178 bytes, 2026-12-07 08:23) and `tc455b_reg_d4644247....reg`
  (719,324 bytes, 08:36) - the backups of those runs, kept (a restore that failed or a run cut off);
  they hold stored credentials too. Neither the run nor its reviewers changed or deleted them.
- The 449 probe I1 measured `HISTORY-TIME` 1.66 s against its 1 s limit in 466's runs while this
  value was in place; feature 466 now removes `GitPath` for the duration of a 449 probe
  (`Set-GcProbeEnv` in `specs/449-git-client-plugin/probe/gc_probe_lib.ps1`), but the real key still
  holds it - the agent does not change the maintainer's own settings.

## Expected

- Person: remove the value `GitPath` (and check `AllowForcePush`, `RestoreTabs`, `BackgroundFetch`,
  `BackgroundFetchMinutes`, `QuickSync`, `ConfirmHarmless` are what you want - or restore the Git
  Client options from the older of the two `tc455b_reg_*.reg` exports if it predates the 455 runs)
  in Git Client options or with `reg delete "HKCU\Software\Tandem
  Commander\Settings\Plugins Configuration\GITCLIENT\Options" /v GitPath` while no Tandem Commander
  runs; then delete the two `%TEMP%\tc455b_reg_*.reg` files (they hold stored credentials).
- Agent: find how the value escaped the 455 probes' backup and restore (a restore that misses the
  `Plugins Configuration` subtree, a run cut off, or a plug-in writing its options at exit after the
  restore) and make the restore cover it, with a negative control; check the other probes that set
  plug-in options the same way.
- Agent, same area (review 4 of 466, severity 2): a failed restore must be visible in the result.
  Since 466 the 449 probes I1-I4 keep the backup and count `$fails++` when `Restore-Reg` is not
  identical, but their exit code / `FAIL rows` is `max($fails, FAIL rows)`, so with other FAIL rows
  the restore failure shows only in the `Registry: NOT restored identical - the backup is kept` line
  (`probe_i1.ps1`, `probe_i2.ps1`, `probe_i3.ps1`, `probe_i4.ps1`, the `finally` and the `FAIL rows`
  lines); 466's `diag_ctx466.ps1` / `diag_rows466.ps1` always exit 0 (their synopsis says "exit code
  = number of FAIL rows") and `diag_rows466.ps1` prints `Registry restored` after a failure. A
  `REGISTRY` row in each would make it unambiguous.

## Log

- 2026-12-12 — created (source review:466)
