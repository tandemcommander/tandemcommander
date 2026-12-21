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
- `menucheck.py` (new): the rule (accelerator removed, `&&` kept, case-insensitive; a different popup
  count is a finding) and the CLI of `contracts/menucheck-cli.md`.
- `src/vcxproj/build_langs.ps1`: the template export became `Export-EnglishTemplates`; build mode
  exports a fresh set into `<build>\tandemcommander\translator\menucheck-templates` and runs
  `python -m translate.menucheck` over every language folder for the modules in scope; a finding, a
  missing template or a failed export fails the build.

Unit tests `tools/test_translate_match.py` (17): before (old matcher) 16 fail / 1 passes
(`probe/result_unittest_before.txt`); negative control `NEG_TOOLS=<main's tools/translate>` the same
16 fail (`probe/result_unittest_negative_main.txt`); after: 17 OK (`probe/result_unittest_after.txt`).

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
- `python -m unittest tools/test_translate_match.py` -> 17 OK; `python tools/test_bin_help.py` -> OK.
- `.\build.cmd full` -> BUILD SUCCEEDED; its language step printed `menucheck: 0 finding(s) in 236 file(s)`
  and `version check: 198 language module(s) OK across 22 module(s)`.
- Built modules (the item's "check the built .slg files"): `probe/export_built_slg.ps1` exports the 40
  built `.slg` of the 5 modules x 8 shipped languages back to `.slt`, then
  `python -m translate.menucheck --translations <export>`: before (Debug build of main) **48 menus**
  (184 pairs, `probe/result_menucheck_built_before.txt`), after **0** (`probe/result_menucheck_built_after.txt`).
  Czech viewer now: "&Soubor", "&Jiné soubory", "&Upravit", "&Najít", "&Zobrazit", "&Možnosti", "Ná&pověda".
- saltests: not run - nothing under `src/` (core or `src/common/`) changed. GUI probe: none - the built
  modules are checked directly; opening a translated window is a person check (release checklist).
