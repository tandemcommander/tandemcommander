---
title: Release checklist line of feature 425 shows a garbled Czech folder name
type: bug
status: open
severity: 2
area: tooling
source: review:440
who: agent
created: 2026-12-01
updated: 2026-12-04
verified: -
effort: S
feature: -
related: [manual-checks-owed-before-the-next-release]
depends-on: []
reason: -
---

# Release checklist line of feature 425 shows a garbled Czech folder name

## Problem

A person check of the release checklist (`manual-checks-owed-before-the-next-release`, *Steps*,
the line ending `(feature 425)` about the plug-in's *Windows folders* entry with hot key `-`)
names the Czech text as `SloÄąÄľky Windows` instead of `Složky Windows`: the UTF-8 bytes were read
in code page 1250 twice (`ž` -> `Ĺľ` -> `ÄąÄľ`). A person running the check cannot compare the
label on screen with it.

## Evidence

- `git show main:backlog/items/manual-checks-owed-before-the-next-release/desc.md`, line 92 at
  `c75c1737`: `*SloÄąÄľky Windows*`.
- Found by review 2 of feature 440 (`specs/440-clipboard-bitmap-pictview/fix-log.md`, *Review 2*),
  which had garbled the same line once more and line 113 (feature 431) by writing the whole *Steps*
  section through Windows Python's code-page stdin; 440 restored `main`'s text and only appended
  its lines.
- The checklist's own rule (`/tandem-backlog` `SKILL.md` §0.3): a run may only append lines, never
  change them - so 440 did not repair this line.

## Expected

The line reads `*Složky Windows*`; nothing else in the checklist changes.

## Notes

Probable cause: a run rewrote *Steps* with `{"markdown": ...}` built from `BL show --json` piped
into a Windows Python that decoded stdin in the console code page (the trap 440 measured). Writing
the JSON with `ensure_ascii=True` from a UTF-8 file read, or using `{"append": ...}`, avoids it.
Repairing the line needs the maintainer (or a run the maintainer asks) because of the append-only
rule above.

## Log

- 2026-12-01 — created (source review:440)
- 2026-12-04 — moved to Next position 2
