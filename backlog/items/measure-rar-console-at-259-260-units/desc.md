---
title: Measure the RAR console program at 259 and 260 units and on long paths
type: tech-debt
status: new
severity: 3
area: archives
source: leftover:524
who: both
created: 2026-12-22
updated: 2026-12-22
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Measure the RAR console program at 259 and 260 units and on long paths

## Problem

Feature 524 lets 7-Zip's console program take archive names and targets of any length Windows takes,
but keeps RAR (and unknown external archivers) at 259 UTF-16 units: whether `Rar.exe` / `UnRAR.exe`
open and write paths of 260 units or more, and whether they take `\\?\` paths, was not measured -
RAR is not installed on the machine of the run. If RAR takes long paths, users of RAR archives in deep
folders are refused needlessly; if it does not, the rule is right and only needs its evidence.

## Evidence

- `src/pack.h` / `src/pack1.cpp` `PackExternalArchiveNameFits`, `PackUnpackerTakesLongTarget` (feature 524): 7-Zip by
  UID gets Windows' limit, RAR and unknown archivers the classic 259 units.
- `specs/524-byte-limits-kept/fix-log.md`, *T017-T019*: "RAR is not installed: its 259-unit rule is
  covered by saltests only".

## Expected

With `Rar.exe` installed (a person installs WinRAR), a measurement in the style of
`specs/524-byte-limits-kept/probe/m524.cpp`: list, extract, pack and delete with archive names and
targets of 259, 260 and 300 units (ASCII and CJK), with and without `\\?\`; the results recorded, and
the rule for RAR's UID changed to what RAR takes (with saltests and a probe row), or kept with the
measurement as its evidence.

## Notes

`who: both`: the code and the measurement are an agent's; installing WinRAR on the test machine is a
person's step.

## Log

- 2026-12-22 — created (source leftover:524)
- 2026-12-22 — set who=both
