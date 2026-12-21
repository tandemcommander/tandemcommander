---
title: Translation merge: menus get the last caption, bundles need a re-key
type: bug
status: in-progress
severity: 6
area: translations
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-21
verified: 2026-12-21 2dcccb124
effort: M
feature: 517
related: [translate-merge-bundle-rekey, translate-merge-keeps-a-stale-machine-translation-when-the]
depends-on: []
reason: -
---

# Translation merge: menus get the last caption, bundles need a re-key

## Problem

In all eight shipped translations the top menus of some windows all carry the caption of the last one.
In the Czech internal viewer every menu is called "Nápověda" (Help). The commands inside are right, but
the user cannot tell the menus apart. Affected: the internal viewer, File Comparator, Disk Map, two
FTP menus and ZIP. English is right.

Merged from `translate-merge-bundle-rekey` (Translation merge keys by bundle ordinal; removing a bundle needs a re-key):

The translation merge tool keys string tables by bundle ordinal (`tools/translate/match.py` `entry_key` includes it). When a removal empties a 16-id bundle, every later bundle changes its ordinal and the merge sees their strings as new: 079 paid DeepL for the displaced rows; 084's first dry run reported 456 gaps per language until `probe/rekey_stringtables.py` re-keyed the committed input (then 15 - exactly the new strings).

## Evidence

Measured in the released 0.6.1 language modules and in `translations/*/*.slt` at f48b4167: 48 menus =
8 languages (cs, de, es, fr, hu, nl, ro, sk) x 6 menus: `salamand` 6010 (7 popups, with the submenu
"Other Files"), `filecomp` 600 (5), `diskmap` 109 (5), `ftp` 1105 (3) and 1109 (6), `zip` 400 (3).

Cause: `tools/translate/match.py`, `entry_key` and `index_entries`. A row is keyed by (section kind,
section number, entry id). Popups have no id and all get 0, so the last row overwrites the others.

Introduced by `220cb72b` [038], 2026-07-26; present since 0.1.0. The correct translations are in
`3945ecf7` under the same paths; the number of popups agrees in all 48 menus. Attached:
`broken-menus.csv` (present and original captions). Dialogs and string tables have no such repeated
ids in Czech and German.

Merged from `translate-merge-bundle-rekey` (Translation merge keys by bundle ordinal; removing a bundle needs a re-key):

Migrated from specs/NEXT-WORK.md §A item 16 (L369) (at 7993914c). specs/084-archiver-cleanup/fix-log.md, *Bundle-ordinal hazard* (~line 244); specs/084-archiver-cleanup/probe/rekey_stringtables.py; specs/166-translation-layout/fix-log.md *Left* ("The bundle re-key of the merge tool ... not touched"). CLAUDE.md rule (084): removing whole bundles needs a re-key first.

## Expected

Each popup has its own translated caption in all eight languages. The merge tool keeps them when it
runs again, and a check fails when a translated menu repeats a caption that differs in English.

Merged from `translate-merge-bundle-rekey` (Translation merge keys by bundle ordinal; removing a bundle needs a re-key):

The merge identifies a string by its bundle's base id (id // 16) or by the id itself, so removing a bundle needs no manual re-key; a dry run after such a removal reports only the new strings.

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Approach

Key a popup by its position in the menu (or by its path of popups), not by id 0, in matching, merging
and gap detection. Restore the captions from `3945ecf7` after comparing the English captions of then
and now; translate again only where the English changed. Run the two-stage `.slt` refresh and check the
built `.slg` files, not only the `.slt`. Check every language, also those that are off.

Merged from `translate-merge-bundle-rekey` (Translation merge keys by bundle ordinal; removing a bundle needs a re-key):

Fold 084's `rekey_stringtables.py` logic into `tools/translate` (`match.py`), with a test on a fixture that removes a bundle.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

Merged from `translate-merge-bundle-rekey` (Translation merge keys by bundle ordinal; removing a bundle needs a re-key):

2026-12-20: `translated-menus-show-the-last-caption-on-every-popup` changes the same function (`entry_key`) for menus; do that one first.

2026-12-20: the maintainer merged related items into this one to save runs; every *Expected* above, its own and the merged ones, is part of this item.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — attached broken-menus.csv (6.0 KB)
- 2026-12-20 — moved to Next
- 2026-12-20 — Problem of translate-merge-bundle-rekey merged in
- 2026-12-20 — Evidence of translate-merge-bundle-rekey merged in
- 2026-12-20 — Expected of translate-merge-bundle-rekey merged in
- 2026-12-20 — Approach of translate-merge-bundle-rekey merged in
- 2026-12-20 — Notes of translate-merge-bundle-rekey merged in
- 2026-12-20 — merged with translate-merge-bundle-rekey to save runs (maintainer 2026-12-20)
- 2026-12-20 — merge note
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-21 — verified at 2dcccb124: present at 2dcccb12: all 66 menus with 2+ popups (6 menus x 11 languages) show one caption on every popup; 3945ecf7 had 0; match.py keys popups (id 0) by one key
- 2026-12-21 — run started, feature 517
