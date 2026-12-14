---
title: Probe library fails to verify the registry restore when started from PowerShell 7
type: tech-debt
status: new
severity: 3
area: tooling
source: review:475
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

# Probe library fails to verify the registry restore when started from PowerShell 7

## Problem

The shared GUI-probe library `specs/098-long-path-overruns/probe/fix_probe_lib.ps1` (used by most
hidden-desktop probes) restores the product's registry key with `reg import` and then proves the restore
by hashing the backup and a fresh export with `Get-FileHash`. When a probe is started from a PowerShell 7
session, the child `powershell.exe` (Windows PowerShell 5.1) inherits PowerShell 7's `PSModulePath`, the
5.1 `Microsoft.PowerShell.Utility` module does not load, `Get-FileHash` fails, and the script stops: the
result file is not written and the backup (`%TEMP%\tc<NNN>_backup.reg`, `.check`) and the probe's fixture
folder stay in `%TEMP%`. The registry itself has already been re-imported, but the probe cannot say so.

## Evidence

- Review 2 of feature 475 (refute-first agent, 2026-12-14): the probe
  `specs/475-uniso-dmg-adc-bounds/probe/dmg475_probe.ps1`, started from PowerShell 7, failed at
  `Get-FileHash` after `reg import`; setting `PSModulePath` to the Windows PowerShell 5.1 default avoided
  it. Recorded in `specs/475-uniso-dmg-adc-bounds/fix-log.md`, *Review 2*, NOTE 2.
- Site: `fix_probe_lib.ps1`, function `Restore-Reg`, the line
  `$ha = (Get-FileHash -LiteralPath $File).Hash; $hb = (Get-FileHash -LiteralPath $check).Hash` (at 2fef8674).

## Expected

`Restore-Reg` verifies the restore under any host (e.g. hash with `[Security.Cryptography.SHA256]`
directly, or `tools/run_on_hidden_desktop.ps1` starts the child with a clean `PSModulePath`), and a probe
that fails after the import still writes its result and removes its backup and fixture.

## Notes

- Not verified by the run of 475: its own probe runs (started from the session's PowerShell tool through
  `powershell -File tools\run_on_hidden_desktop.ps1`) restored and verified the registry
  (`identical=True`); the failure depends on how the reviewer's host started the child.

## Log

- 2026-12-14 — created (source review:475)
