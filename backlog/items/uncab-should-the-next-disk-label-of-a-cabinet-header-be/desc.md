---
title: UnCAB: should the next-disk label of a cabinet header be checked at all
type: decision
status: new
severity: 3
area: other-plugins
source: review:479
who: person
created: 2026-12-14
updated: 2026-12-14
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# UnCAB: should the next-disk label of a cabinet header be checked at all

## Problem

Feature 479 (backlog item `uncab-a-member-named-with-dotdot-is-extracted-outside-target`) made UnCAB accept
the next-cabinet **and** the next-disk name of a cabinet header only as a plain name (no `\`, `/`, `:`,
not only dots / spaces), as the item's *Expected* asked; otherwise the whole cabinet is refused with a
message. The next-disk name is a free-text label that the plug-in only shows in the "insert next disk"
dialog - it is never used as a path. Windows' own `makecab` accepts any label, so a valid set made with
`.Set DiskLabelTemplate=Setup: Disk */3` is now refused ("The cabinet names its next volume or disk with
a path instead of a plain name. The cabinet was refused."), with no security gain.

## Evidence

- Review 1 of feature 479 (`specs/479-uncab-dotdot-name/fix-log.md`, *Review*), finding SHOULD-2: the
  reviewer's probe row `MKCOLON-UNP` (makecab set, label `Setup: Disk */3`) -> 0 of 2 files, the refusal box.
- The label is display only: `src/plugins/uncab/dialogs.cpp:167` `SetDlgItemTextU8OrAcp(Dlg, IDC_DISKNAME,
  DiskName)` is its only use (at bc78a2fc).
- The rule: `src/plugins/uncab/cabname.h` `CabNextNamesAccepted` (feature 479, contract C3); an empty
  label is accepted since review 1 (MUST finding: makecab writes an empty label for an empty template).

## Expected

The maintainer chooses A or B; with B a small feature drops the disk-label part of `CabNextNamesAccepted`
(saltests checks and probe row adjusted, the message text may then go back to "next volume").

## Question

Should UnCAB keep refusing a cabinet whose header names its next **disk** label with `\`, `/`, `:` or only
dots and spaces, although the label is only displayed?

## Options

- **A - keep the check** (the item's *Expected* as implemented by 479). Costs: a valid set with such a
  free-text label (`Setup: Disk 1`) cannot be listed or unpacked at all; no security benefit known.
- **B - check only the next-cabinet name** (the one joined to a path). Costs: none known; a hostile label
  is shown as text in the dialog (a control, no path).

## Recommendation

B - the label never reaches a file API; refusing valid sets for it is a regression without a gain.

## Log

- 2026-12-14 — created (source review:479)
- 2026-12-14 — related item uncab-a-member-named-with-dotdot-is-extracted-outside-target done in feature 479
