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
