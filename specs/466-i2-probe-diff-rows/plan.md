# Implementation Plan: Git Client probe I2 - diff rows that do not depend on the tester's settings

**Branch**: `466-i2-probe-diff-rows` | **Date**: 2026-12-12 | **Spec**: [spec.md](spec.md)
**Input**: Feature specification from `specs/466-i2-probe-diff-rows/spec.md`

## Summary

Probe I2 of feature 449 failed three rows in 461's regression although the product stages and
discards exactly the selected rows (measured at 37a59df4, see spec *Background*). The probe is made
independent of the tester's environment: it pins the Git Client's diff options and removes the
saved diff placement for its run, measures the diff body's real row height before clicking, and
refuses to post a stage / unstage / discard command when the click did not select what the row
intends. Probes I1-I4 set the saved Git Client tabs aside for their run (data safety). No product
change. The item has no maintainer decisions to follow.

## Technical Context

**Language/Version**: Windows PowerShell 5.1 probe scripts (pure ASCII), C# helpers via `Add-Type`
(existing `Tc449`, `Drv098f`)
**Primary Dependencies**: `specs/098-long-path-overruns/probe/fix_probe_lib.ps1` (registry backup /
restore, process helpers), `specs/449-git-client-plugin/probe/gc_probe_lib.ps1` (Git window helpers),
`tools/run_on_hidden_desktop.ps1`
**Storage**: the product's registry key `HKCU\Software\Tandem Commander` - backed up, changed for
the run, restored and hash-compared (existing)
**Testing**: the probes themselves on the hidden desktop; the old probe under a changed option as
the negative control
**Target Platform**: Windows 11, Debug x64 build
**Project Type**: test tooling of a desktop application
**Performance Goals**: the row-height calibration adds at most ~40 synchronous clicks per diff window
**Constraints**: never touch the person's repositories; registry restored identical; no product
change (`src/` untouched); probes stay pure ASCII
**Scale/Scope**: `gc_probe_lib.ps1` (one new helper), `probe_i2.ps1` (pinning, calibration,
selection checks, a `-PreSet` test parameter), `probe_i1/i3/i4.ps1` (one call each)

## Constitution Check

| Principle | Check |
|---|---|
| I Build reproducibility | no build change - PASS |
| II Backward compatibility | no product change; registry restored identical - PASS |
| III Incremental modernization | probe-only change - PASS |
| IV Windows commitment | n/a - PASS |
| V Plugin architecture preservation | plug-in ABI untouched - PASS |
| VI UI consistency | no UI change - PASS |

No violations; re-checked after design: unchanged.

## Project Structure

### Documentation (this feature)

```text
specs/466-i2-probe-diff-rows/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md, tasks.md
├── fix-log.md, closing-report.md
└── probe/   diag_rows466.ps1, diag_ctx466.ps1 (measurement), measure_*.txt, result_*.txt
```

### Source Code (repository root)

```text
specs/449-git-client-plugin/probe/
├── gc_probe_lib.ps1   # + Set-GcProbeEnv (saved tabs aside; optionally the diff options pinned)
├── probe_i1.ps1       # + Set-GcProbeEnv after Set-Config
├── probe_i2.ps1       # + Set-GcProbeEnv -PinDiff, row-height calibration, selection checks, -PreSet
├── probe_i3.ps1       # + Set-GcProbeEnv
└── probe_i4.ps1       # + Set-GcProbeEnv
```

**Structure Decision**: the probes stay in feature 449's folder (later regressions run them from
there); feature 466 keeps its measurements and results in its own `probe/`.

## Complexity Tracking

None.
