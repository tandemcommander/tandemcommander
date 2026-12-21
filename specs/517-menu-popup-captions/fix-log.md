# Fix log - 517-menu-popup-captions

Backlog item `translated-menus-show-the-last-caption-on-every-popup` (with the merged
`translate-merge-bundle-rekey`). Run of 2026-12-21, `main` at 2dcccb12.

Maintainer decisions: "one feature, never split" - binding (the item is done whole); "ten attempts /
ten reviews" - a procedure decision, not followed as a decision (SKILL.md step 3.0); the same counts
apply through the batch instructions of 2026-12-20.

## Measurement before (HEAD 2dcccb12)

- `python specs/517-menu-popup-captions/probe/dupkeys.py .` (parses every `translations/*/*.slt` with
  `tools/translate/slt.py`; a menu counts when 2+ popups (id 0) share one caption with the accelerator
  removed, case-insensitive) -> **66 menus** = 6 menus (salamand 6010, filecomp 600, diskmap 109,
  ftp 1105, ftp 1109, zip 400) x 11 language folders, also the disabled russian, ukrainian,
  chinesesimplified. 58 of them byte-identical, 8 differ only by an accelerator the dedupe moved
  (dutch 4, romanian 3, french zip 400). No other repeated entry id in any DIALOG / MENU / STRINGTABLE
  section. Result: `probe/result_dupkeys_before.txt`.
- Same script on `3945ecf7` (the Open Salamander import; its files have LF line ends, normalised to
  CRLF by the script) -> **0**. `probe/result_dupkeys_3945ecf7.txt`.
- Built modules: `probe/export_built_slg.ps1` (gen_atp + `translator.exe -quiet-export-slt` on the built
  Debug `<language>.slg`, read-only) -> czech salamand 6010 = 7 x "Ná&pověda", czech filecomp 600 =
  5 x "&Nápověda", german salamand 6010 = 7 x "&Hilfe", german filecomp 600 = 5 x "&Hilfe".
- Cause confirmed by reading `tools/translate/match.py`: `entry_key` = (kind, section, entry id); a
  popup's id is 0, so `index_entries` keeps the last legacy popup and `match()` writes `plan[key]` once
  per popup - the last assignment wins and `build_slt` reads that one value for every popup. The same
  shared key `MENU:<n>:0` in `.origin`.
- English then / now: the popup captions of the 6 menus are identical at 3945ecf7 and HEAD
  (`git show 3945ecf7:<file> | grep POPUP` vs the file: `src/lang/lang.rc2`,
  `src/plugins/{filecomp,zip,ftp}/lang/lang.rc`,
  `src/plugins/diskmap/DiskMap/Resources/DiskMap.Language.English.rc2`; diskmap's "C&ushion Design" is
  inside `#ifdef _DEBUG_provizorne_blokuju_Petr`, not exported, at both). Context-menu roots
  (`POPUP ""`) are not exported by the Translator.
- Bundle ordinal: `match.py` keys a string `(STRINGTABLE, <section ordinal>, id)`; 084 needed
  `probe/rekey_stringtables.py` (456 -> 15 gaps per language). Reproduced below with a unit test.

## Work

### Tool (tools/translate)

- `match.py`: entry key per row from `section_slots` - a popup's slot is `#popup:<anchor>:<rank>`
  (anchor = id of the first command row after it, `end` if none; rank among earlier popups with the
  same anchor); `identity()` drops a string's bundle ordinal; `index_identities()` maps identity ->
  (legacy row, its own entry key); `match()` reads provenance under the legacy row's key and applies
  `redo_accelerators` itself (it used to be applied in `load_origin` with template keys, which would
  miss a renumbered bundle).
- `merge.py`: plan / output / `.origin` keys from `section_keys`; `load_origin(language, module,
  redo_machine)`; `build_slt(..., redo_accelerators)`; every MENU section is checked with
  `menucheck.repeated_popup_captions` (Coverage.menu_repeats); a repeat makes the run exit 1 after
  writing. Unused `legacy_index` / `legacy_sections` / `import re` removed.
- `menucheck.py` (new): the rule (accelerator removed, `&&` kept, case-insensitive; popups paired by
  key, a stale one ignored - review 1) and the CLI of `contracts/menucheck-cli.md`.
- `src/vcxproj/build_langs.ps1`: the template export became `Export-EnglishTemplates`; build mode
  exports a fresh set into `<build>\tandemcommander\translator\menucheck-templates` and runs
  `python -m translate.menucheck` over the languages it builds (review 1: the enabled ones) for the
  modules in scope; a finding, a missing template or a failed export fails the build.

Unit tests `tools/test_translate_match.py` (17 at first, 25 after review 1): before (old matcher) 16 fail / 1 passes
(`probe/result_unittest_before.txt`); negative control `NEG_TOOLS=<main's tools/translate>` the same
16 fail; after review 1 22 of 25 fail (`probe/result_unittest_negative_main.txt`); after: 25 OK (`probe/result_unittest_after.txt`).

### Check on real data

- `python -m translate.menucheck` (from `tools/`, templates of HEAD) on the translations of main:
  **66 menus** (253 popup pairs) in 236 files, exit 1 (`probe/result_menucheck_before.txt`); after the
  repair: 0 findings, exit 0.
- `build_langs.cmd --module filecomp` with main's `translations/czech/filecomp.slt` checked out:
  4 findings, the build fails (exit 1, `probe/result_buildlangs_negative.txt`); with the repaired
  file: `menucheck: 0 finding(s) in 11 file(s)`, exit 0. `--export-templates` still 22/22.

### Data repair

- `probe/restore_popup_captions.py build/tandemcommander/translator/templates`
  (`probe/result_restore.txt`): 273 popups restored from 3945ecf7 as `human`; 15 last popups kept
  (their collapsed text is their own translation; the original was English); 31 popups made
  `english_fallback` (original = English): 8 in enabled languages (cs/sk/ro ftp "&Log", fr "&Options"
  x4, nl salamand "&Edit") and 23 in ukrainian, which never had a human translation (machine-only
  since 038) and is disabled - it keeps them English until it is re-enabled and merged (no DeepL for
  a language that does not ship, 039). 99 `MENU:<n>:0` keys removed from `.origin` files, 33
  single-popup menus kept their provenance under the new key.
- Pins (`translations/ui-overrides.json`, `_feature_517`): ftp `#&Log` = "&Log" for cs/sk/ro (the
  module's established term: "Zobrazit &log...", "FTP Logy", "Log-uri"); zip fr `#&File` = "&Fichier"
  (the legacy caption was the typo "&Fchier"; MENU 850 already "&Fichier"); salamand nl `#&Edit` =
  "B&ewerken" (the module's two "&Edit" strings 13060/13320; DeepL's "&Bewerken" had been
  re-accelerated to "Bewerke&n" and pushed "Ope&nen" to "O&penen" - that machine row was put back to
  "Ope&nen", stable on the next merge).

### Translations (stop-rules §2.13)

- Step 0: no `.rc` / `.rh` change - the entries are the 8 popup gaps of enabled languages above.
- Build + `build_langs.cmd --export-templates` (22/22). Dry run per module: salamand fr 1 / nl 1,
  filecomp fr 1, diskmap fr 1, ftp cs 1 / fr 1 / ro 1 / sk 1, zip 0 - exactly the 8 gaps.
- Real merge `--formality prefer_more --budget 2200` per module: 41 DeepL characters, 0 validation
  failures, 0 menu repeats. Read-back: fr "Opt&ions" / "O&ptions" (accelerator moved by the dedupe,
  wording "Options"), cs/sk/ro "&Log" (pinned), nl "B&ewerken" (pinned), fr zip "&Fichier" (pinned).
- Second merge of all 5 modules: 0 gaps in every language, 0 bytes changed (SC-002).
- `python -m translate.slt --verify`: round-trip byte-exact for every file (306 files).
- Scoped diff against main (`probe/scoped_diff.py main`, `probe/result_scoped_diff.txt`): 255 popup
  rows, 51 dialog geometry rows (layout drift: cs 5, nl 8, fr 6, de 6, hu 8, ro 6, sk 6, es 6), 451
  `.origin` popup keys, **0 other changes** (FR-006).

### Bundle removal on real data

`probe/bundle_removal.py <tools> <templates>` removes `[STRINGTABLE 40]` (14 rows) from the salamand
template and renumbers the later sections (1076 rows): main's matcher 1074 gaps per language (1075
nl); 517's matcher 0 gaps, discarded = 504 skip rows + 14 removed rows
(`probe/result_bundle_removal.txt`). ("discarded" also counts the legacy rows of skip entries - the
same 504 with the old and the new matcher, a pre-existing quirk of the statistic.)

### Checks (step 6)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `python -m unittest tools/test_translate_match.py` -> 17 OK (25 after review 1); `python tools/test_bin_help.py` -> OK.
- `.\build.cmd full` -> BUILD SUCCEEDED; its language step printed `menucheck: 0 finding(s) in 236 file(s)`
  and `version check: 198 language module(s) OK across 22 module(s)`.
- Built modules (the item's "check the built .slg files"): `probe/export_built_slg.ps1` exports the 40
  built `.slg` of the 5 modules x 8 shipped languages back to `.slt`, then
  `python -m translate.menucheck --translations <export>`: before (Debug build of main) **48 menus**
  (184 pairs, `probe/result_menucheck_built_before.txt`), after **0** (`probe/result_menucheck_built_after.txt`).
  Czech viewer now: "&Soubor", "&Jiné soubory", "&Upravit", "&Najít", "&Zobrazit", "&Možnosti", "Ná&pověda".
- saltests: not run - nothing under `src/` (core or `src/common/`) changed. GUI probe: none - the built
  modules are checked directly; opening a translated window is a person check (release checklist).

## Review

### Review 1 (independent agent, refute-first) and a second opinion (codex)

Review 1 at 9bcddcc6 - MUST 1, SHOULD 2, NOTEs:

- **M1** the build's menu check covered the disabled languages too, and a popup count unlike the
  template's was a finding: the next popup added to an English menu would have failed every build on
  ru/uk/zh-CN, which are never merged while off. Fixed: `build_langs.ps1` passes `--language` for each
  language it builds (the build now checks 176 files = 22 modules x 8, the CLI alone still all 236);
  `menucheck` pairs popups by key and ignores a popup or MENU section the template does not have
  (stale). Tests `test_stale_popup_is_not_a_finding`, `test_pairs_by_identity_not_position`.
- **S1** the forward rank could give a submenu the caption of the outer popup after a popup was
  inserted. Fixed with `PopupShape` (below).
- **S2** `menucheck` / `merge` crashed printing a caption on a cp1250 console. Fixed: `safe_output()`
  (`backslashreplace`) before printing findings.
- NOTEs: stop-rules §2.13 step 3 still named renumbered bundles as a cause of extra gaps, step 4 did not
  say what the merge's new exit 1 means - both updated. Ukrainian popups other than the last are now
  English (`english_fallback`): Ukrainian never had a human translation and is off; it is translated
  when it is enabled and merged (recorded under *Data repair*). Cost: the build exports the 22
  templates once more (~20 s). Pre-existing, reproduced with main's tools too (not 517):
  - Spanish 1 gap = `spanish/pictview` `STRINGTABLE:44:4299` `english_fallback`, the leftover row
    stop-rules §2.13 step 3 already names as its example;
  - a merge of `sftp` changes its `.origin` (e.g. `STRINGTABLE:6:96` machine -> human) and its
    `VERSION` 184 -> 200: the committed sftp files predate its pins in `ui-overrides.json` (a pinned
    row is recorded `human` by design) - the next §2.13 refresh of sftp normalises them; nothing is
    lost (severity 1, no item);
  - `discarded` counts skip rows (recorded under *Bundle removal*).

codex (read-only, `git status --short` unchanged) - 10 claims, each checked in the code:

1. a command moved from one popup to another carried the wrong caption; 2. a nested popup inserted
   before an outer one took its caption -> `PopupShape` (`commands` = ids up to the next popup,
   `chain` = popups sharing the anchor, `last`): a caption is carried only when the chains are equal
   and one command set contains the other (or both are empty); otherwise the popup is a gap.
   Tests: command moved -> both gaps; command added -> caption kept; popup inserted into a chain ->
   gaps; command inserted after an outer popup -> gaps.
3. a `.origin` written before 517 has one `MENU:<n>:0` key -> applied to the last popup of the
   section (the one whose text that key described). Test with a pre-517 sidecar.
4. `index_identities` with `setdefault` made the first of two rows with one id win, the old code the
   last -> last wins again. Test.
5. `menucheck` paired popups by position -> by key (see M1).
6. `load_origin`'s positional parameters changed -> `redo_machine` keyword-only.
7. `Invoke-Translator` passed a path with a space unquoted (`Start-Process -ArgumentList` joins with
   spaces) -> arguments with whitespace are quoted. Measured with a junction `%TEMP%\tc build sp` to
   the build folder: 517's script `-ExportTemplates` 22/22 exit 0, build mode `menucheck: 0 finding(s)
   in 176 file(s)` exit 0; main's script hung in `translator.exe -quiet-export-slt C:\Users\...\tc build
   sp\...` (split arguments, an invisible error box) and was killed - a pre-existing defect of the
   export (not only of 517's new call), severity 3, fixed here. That run emptied
   `build\tandemcommander\translator\templates`; re-exported with `build_langs.cmd --export-templates`
   (22/22).
8. `entry_key` failed for a row not in its section -> a non-popup row needs no section. Test.
9. an undecodable `.slt` crashed `menucheck` -> reported as `unreadable`, exit 1. Test.
10. output encoding -> S2.

Checks after the fixes: unit tests 25 OK; negative control `NEG_TOOLS=<main's tools>` 22 of 25 fail
(11 failures, 11 errors); `menucheck` on the committed translations 0 findings in 236 files; merge dry
run of salamand / filecomp / diskmap / ftp / zip 0 gaps in all 8 languages, the real merge 0 bytes
changed (the shape check turns no real popup into a gap); `probe/bundle_removal.py` unchanged (main
1074 gaps a language, 517 0); `.\build.cmd full` BUILD SUCCEEDED, `menucheck: 0 finding(s) in 176
file(s)`, `version check: 198 language module(s) OK across 22 module(s)`.

### Review 2 (independent agent, refute-first) at e2dc9dd7

No MUST. Re-measured: `probe/dupkeys.py` 0; menucheck on main's translations 253 findings / exit 1,
on HEAD 0; built `.slg` of the 5 modules x 8 languages exported: 0 findings in 40 files; dry run 0
gaps except the known spanish/pictview row; scope of the data change 255 popup rows + 51 geometry
rows, nothing else; 278 popup captions equal to 3945ecf7, the 12 others explained.

- **S1** the shape check still let a caption move when a command moved between popups whose key
  and chain agree (a popup removed and its command joining the next: `&Help` got `&Hledat`; a new
  popup taking another's first command). Fixed: `PopupShape.others` (the command ids under the
  section's other popups); `carries` refuses when a command came from or went to another popup.
  Three tests (`test_removed_popup_whose_commands_join_the_next`,
  `test_new_popup_taking_the_first_command_of_another`, `..._of_a_later_one`): they fail with the
  matcher of e2dc9dd7 (3 failures) and pass now; 28 OK. On the real data the dry run of every module
  is unchanged (0 gaps; Spanish 1 = pictview).
- **S2** French "Options" popups (original "&Options", the same word as the English) had become
  "Opt&ions" / "O&ptions" (the merge's dedupe treats a flat MENU section as one scope), and nl
  filecomp "&Help" had become "Hel&p". Pinned (`ui-overrides.json`, `_feature_517`): french
  `#&Options` = "&Options" in salamand, filecomp, diskmap, ftp, zip; dutch filecomp `#&Help` =
  "&Help". In salamand the pin also gives the main window's and Find's menu-bar strings 13140 / 13340
  "&Options" (were "Op&tions"; 13140 is "&Options" at 3945ecf7) - checked only against the other
  menu-bar captions, which missed the Find dialog's "N&om:" (review 3, M1: 13340 is restored). Romanian "A&jutor" (4 menus, original
  English "&Help") is a translation, consistent in all four - kept.
- NOTEs: the dedupe's flat MENU scope is older than 517 (severity 2-3, the pins cover the cases it
  hit here) - Inbox item; the build's extra template export (~20 s) - accepted; with every language
  off the build would pass no `--language` and check all folders - severity 1, accepted (a build with
  no language is not a configuration that ships).

Checks after: merge of the 5 modules applied the pins (12 files, the rows above only), a second merge
0 bytes changed; `slt --verify` byte-exact (306 files); menucheck 0 in 236 files; `.\build.cmd full`
BUILD SUCCEEDED, `menucheck: 0 finding(s) in 176 file(s)`, 198 language modules OK.

### Review 3 (independent agent, refute-first) at 3679d715

- **M1** the French `#&Options` pin also rewrote 13340 (`IDS_FFMENU_OPTIONS`, the Find window's
  Options menu) from the translator's human "Op&tions" to "&Options". The Find dialog
  (`[DIALOG 2500]`) labels its name field "N&om:", and the Find message loop gives Alt+letter to the
  menu bar first (`src/find.cpp` `IsMenuBarMessage`, `src/menubar.cpp` `IsMenuBarMessageEx`): Alt+O
  would have opened the menu instead of focusing *Nom*. Confirmed in the files (13340 "Op&tions"
  human on main and at 3945ecf7; "N&om:" in DIALOG 2500). Fixed: symbol pin
  `IDS_FFMENU_OPTIONS` = "Op&tions" under salamand/french (a symbol pin wins over a `#text` pin);
  re-merged: 13340 equals main again (text and `human`), a second merge 0 bytes changed. The main
  window's 13140 "&Options" has no clash (no dialog hosts that menu bar; the other captions use
  P, F, É, C, M, d, A). Not drivable on the hidden desktop (no real keyboard): the person check of
  the release checklist covers opening translated menus.
- N1 a command moved inside one popup across a nested submenu's boundary makes the outer popup and
  the submenu gaps (translated again) - the conservative side of the shape check by design (a gap,
  never a wrong caption; FR "a popup whose commands changed becomes a gap"); no such case in the data.
  Accepted, no item.
- N2 the other pinned menus have no duplicate mnemonic at one level; the ZIP SFX dialog's
  "&Options" / "...extracti&on" clash exists in English too (not 517).
- Checked: the 3 "others" tests fail on e2dc9dd7's matcher; dry runs of every module 0 gaps (Spanish 1
  = pictview).

Checks after: 28 unit tests OK; `slt --verify` byte-exact; menucheck 0 in 236 files; `.\build.cmd full`
BUILD SUCCEEDED, `menucheck: 0 finding(s) in 176 file(s)`, 198 language modules OK.

### Review 4 (independent agent, refute-first) at ff384656

No MUST, no SHOULD. Re-measured: 28 tests OK; menucheck HEAD 0 / main 253; re-merge of the 5 modules
in a worktree of HEAD 0 gaps and no change; the `IDS_FFMENU_OPTIONS` pin proven by a negative control
(without it 13340 becomes "&Options" again); every changed popup caption checked against its
siblings at every level of the menu (nesting rebuilt from the English `.rc`) in 8 languages: no
duplicate at HEAD; the windows hosting the menus checked. NOTEs (severity 2, both to the Inbox as one
item, `translated-menu-captions-share-an-alt-letter-with-the-window`): restored original captions of
the ZIP SFX dialog's menu share a letter with the dialog's own controls in cs/sk/de/es/hu/nl (the
controls keep their Alt keys, as on main; only the caption letter is idle), and FileComp's Alt+D
accelerator wins over the restored German "&Datei". Not 517 regressions: on main those popups could
not be told apart at all.

## Left to a person

- T016: open a translated internal viewer and File Comparator (e.g. Czech) and see distinct menu
  captions - a line of the release checklist.
