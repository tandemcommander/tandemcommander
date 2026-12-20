---
title: Six translated menu bars show the same word on every menu
type: bug
status: open
severity: 6
area: translations
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-20
verified: -
effort: M
feature: -
related: [translate-merge-bundle-rekey, translate-merge-keeps-a-stale-machine-translation-when-the]
depends-on: []
reason: -
---

# Six translated menu bars show the same word on every menu

## Problem

In all eight shipped translations the top menus of some windows all carry the caption of the last one.
In the Czech internal viewer every menu is called "Nápověda" (Help). The commands inside are right, but
the user cannot tell the menus apart. Affected: the internal viewer, File Comparator, Disk Map, two
FTP menus and ZIP. English is right.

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

## Expected

Each popup has its own translated caption in all eight languages. The merge tool keeps them when it
runs again, and a check fails when a translated menu repeats a caption that differs in English.

## Approach

Key a popup by its position in the menu (or by its path of popups), not by id 0, in matching, merging
and gap detection. Restore the captions from `3945ecf7` after comparing the English captions of then
and now; translate again only where the English changed. Run the two-stage `.slt` refresh and check the
built `.slg` files, not only the `.slt`. Check every language, also those that are off.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — attached broken-menus.csv (6.0 KB)
- 2026-12-20 — moved to Next
