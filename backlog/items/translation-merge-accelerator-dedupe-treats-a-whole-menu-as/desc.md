---
title: Translation merge: accelerator dedupe treats a whole menu as one scope
type: bug
status: new
severity: 3
area: translations
source: review:517
who: agent
created: 2026-12-21
updated: 2026-12-21
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Translation merge: accelerator dedupe treats a whole menu as one scope

## Problem

When the translation merge gives a menu entry a new machine translation, it moves accelerators so that
no two rows share a letter. It treats a whole `[MENU n]` section as one group. In Windows, though, an
accelerator only has to be unique among the items of one popup, and among the menu-bar captions.
The merge therefore moves letters it does not need to move: a menu-bar caption is moved because a
command in another popup uses the same letter, and the reverse. The user sees an odd accelerator,
for example "Opt&ions" instead of "&Options", and the same caption with a different letter in each
module.

## Evidence

- `tools/translate/layout.py` `dedupe_accelerators` (at e2dc9dd7): "Give every accelerated row in one
  section a distinct accelerator letter". `merge.build_slt` calls it for every section, also MENU.
- Feature 517 (`specs/517-menu-popup-captions/fix-log.md`, *Review 2*, S2): the French popup
  "Options" was machine-translated as "Options" and dedupe made it "Opt&ions" (salamand 6010,
  filecomp 600, ftp 1105) and "O&ptions" (diskmap 109, zip 400). The frozen human commands
  "&Ouvrir...", "C&opie..." in other popups took the O. Dutch filecomp "&Help" became "Hel&p". 517
  pinned these captions in `translations/ui-overrides.json`.
- The merge reports, for example, `duplicate accelerators: 149` for salamand (all languages). Some
  of these are only conflicts across popups, which are not real conflicts.

## Expected

The dedupe of a MENU section works per scope: the menu-bar popup captions form one scope, and each
popup's direct items form another (a nested popup's caption belongs to its parent's items). Letters
that differ only across scopes are never moved. A test covers a caption whose letter appears in
another popup. A dry run of all modules changes no human row, and the report of duplicate
accelerators counts only real ones.

## Notes

- The `.slt` MENU rows are flat (popup rows have id 0, no explicit level); the nesting must be
  recovered as `tools/translate/match.py` `section_slots` / `popup_shapes` do (517). The level of a
  popup is not in the `.slt` text; check whether the Translator export carries an end marker or
  flags (the second number of a row) that give it.
- Severity 3: only an accelerator letter, never a wrong word; 517's pins cover the cases found.

## Log

- 2026-12-21 — created (source review:517)
