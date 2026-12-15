---
title: Settings import misses a running copy from another folder, level or older version
type: bug
status: new
severity: 3
area: data-safety
source: review:495
who: agent
created: 2026-12-15
updated: 2026-12-15
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Settings import misses a running copy from another folder, level or older version

## Problem

The settings import refuses to apply while another copy of Tandem Commander runs, because that copy
writes its own configuration back when it ends and would overwrite what was just imported. Since
feature 495 the process list it asks holds only the copies of one class (the same account at the
same integrity level, with the names of this version), and the extra check added for the other
classes (`CfgImpSameImageRuns`) counts only a process whose full program path is exactly this
copy's. A copy started from another folder (a second installation, a development build, the
portable edition) at another level or under another account, or any copy of 0.6.0 and older (old
object names), is not seen: the import goes ahead and the other copy can later write its settings
over the imported ones (they share `HKCU\Software\Tandem Commander\Settings`).

## Evidence

- `src/cfgimport.cpp` at dd12ef55, `CfgImpOtherInstanceRuns` -> `CfgImpSameImageRuns`: a process of
  this program's file name counts only when `QueryFullProcessImageNameW` gives the same path (or it
  cannot be asked).
- Found by the refute-first review 1 of feature 495 (SHOULD 1, severity about 3, by the reviewer):
  run 0.6.0, or a build from another folder, next to this build and apply a settings import - it is
  not refused.
- Fix-log: `specs/495-session-ipc-trust/fix-log.md`, *Review*.

## Expected

While any other process of this session with this program's file name runs (whatever its path,
level or version), the settings import is refused as it is for a copy in the list; a failure to
look also refuses (fails closed, FR-024 of feature 245).

## Approach

Drop the path comparison: every other process of the session whose executable name equals this
program's counts (a session that cannot be read counts as this session). A sketch was written and
reverted in the 495 run (the run's rule: a review round with only severity 1-3 findings goes to the
Inbox).

## Notes

The portable edition has its own settings file, so a portable copy next to an installed one is a
false refusal with this approach - acceptable (it errs toward refusing), or compare the edition.

## Log

- 2026-12-15 — created (source review:495)
