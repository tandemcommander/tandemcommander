# Closing report - 517-menu-popup-captions
Backlog item: translated-menus-show-the-last-caption-on-every-popup - Translation merge: menus get the last caption, bundles need a re-key
Outcome: closed

## What changed

- `tools/translate/match.py`: a menu popup (id 0) is keyed `#popup:<anchor>:<rank>` (anchor = id of
  the first command row after it, `end` if none; rank among popups with the same anchor). Its caption
  is carried only when its `PopupShape` agrees with the legacy popup's: as many popups share the anchor,
  one command set contains the other, and no command came from or went to another popup; otherwise it
  is a gap (translated again). A string is matched by its id (`identity()` drops the bundle ordinal),
  and its provenance is read under the legacy row's own key, so removing a bundle needs no re-key.
  A pre-517 sidecar key `MENU:<n>:0` applies to the last popup only.
- `tools/translate/menucheck.py` (new): `repeated_popup_captions` and the CLI
  `python -m translate.menucheck` (contract `contracts/menucheck-cli.md`). It finds a translated menu
  that gives popups with different English the same caption; popups are paired by key, and stale ones
  are ignored.
- `tools/translate/merge.py`: uses the new keys. It checks every MENU section and exits 1 after
  writing when a caption repeats.
- `src/vcxproj/build_langs.ps1`: the language-module build exports fresh templates and runs the menu
  check on the languages it builds. A finding fails the build. Translator arguments that contain spaces
  are now quoted (a build folder with a space used to hang the export).
- Translations: 273 popup captions restored from 3945ecf7 and 8 translated (41 DeepL characters).
  Pins in `translations/ui-overrides.json`:
  - cs/sk/ro ftp "&Log";
  - fr "&Options" in 5 modules, with `IDS_FFMENU_OPTIONS` kept as "Op&tions";
  - fr zip "&Fichier";
  - nl "B&ewerken" (salamand) and "&Help" (filecomp).

  99 old `MENU:<n>:0` keys were migrated. Ukrainian (off) keeps English popups until it is enabled and
  merged.
- Docs: `tools/translate/README.md` (*Entry identity*), the rule 084 line of `CLAUDE.md`,
  stop-rules §2.13 steps 2-4.

## Measurements (before / after, commands)

- Committed `.slt` files, `probe/dupkeys.py`: 66 menus collapsed at 2dcccb12 (0 at 3945ecf7); now 0.
- `python -m translate.menucheck` (from `tools/`):
  - main's translations: 253 pairs in 66 menus, exit 1;
  - now: 0 findings in 236 files.
- Built `.slg` exported back (`probe/export_built_slg.ps1`): 48 menus before, 0 after.
- Bundle removal (`probe/bundle_removal.py`, STRINGTABLE 40 removed): main 1074 gaps per language,
  517 0.
- Scoped diff against main (`probe/scoped_diff.py`): only popup rows, 51 dialog layout rows and
  `.origin` popup keys changed.
- Merge dry run of every module: 0 gaps (Spanish 1 = the known `pictview` leftover). A second merge
  changes 0 bytes.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL 0.
- `tools/test_translate_match.py`: 28 OK. Negative control against main's package: 22 of 25 fail.
  The 3 review-2 tests fail on e2dc9dd7.
- `.\build.cmd full`: BUILD SUCCEEDED; `menucheck: 0 finding(s) in 176 file(s)`; 198 language
  modules OK.
- `slt --verify`: byte-exact, 306 files.
- saltests: not run (nothing under `src/` changed). No GUI probe: the built modules are checked
  directly.

## Reviews (findings and what was done)

All four reviews are in `fix-log.md` *Review*.

1. **MUST:** the build check covered disabled languages → `--language`, pairing by key. Also fixed:
   the submenu caption (shape check) and a cp1250 output crash. A codex second opinion (10 points) was
   fixed in the same commit.
2. No MUST. A caption could still be carried across a command that moved between popups → `others`
   check, 3 tests. French Options / Dutch Help accelerators → pinned.
3. **MUST:** the French `#&Options` pin took Alt+O from the Find dialog's "N&om:" → symbol pin
   `IDS_FFMENU_OPTIONS` = "Op&tions".
4. Clean. Two severity-2 notes went to the Inbox.

## Owed to a person (the lines added to the release checklist)

- `manual-checks-owed-before-the-next-release`, one line for feature 517: translated viewer and File
  Comparator menus show distinct captions, and the French Find Alt+O still focuses *Nom*.
- CHANGELOG: the tree has no `## [Unreleased]` section (the newest is the published 0.6.1), so the
  entry below is for the maintainer or the next `/tandem-release`:

  > - **Translated menus showed the same caption on every top menu** (feature 517) - in all eight
  >   translations the internal viewer, File Comparator, Disk Map, the FTP log and rules menus and the
  >   ZIP self-extractor menu named every menu after the last one (Czech viewer: seven times
  >   "Nápověda"). Each menu has its own caption again, and the language build fails when a
  >   translated menu repeats a caption that differs in English. Limit: a few restored captions share
  >   an Alt letter with a control of the ZIP self-extractor dialog or File Comparator's shortcuts;
  >   that menu is then reached with F10.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- `build_langs.ps1` `Invoke-Translator` did not quote paths with spaces; with such a build folder
  the template export hung (severity 3, reproduced through a junction). Fixed.
- French zip "&Fchier" (a typo in the legacy translation) → pinned "&Fichier".

## New Inbox items (slug - title)

- `translation-merge-accelerator-dedupe-treats-a-whole-menu-as` - Translation merge: accelerator
  dedupe treats a whole menu as one scope.
- `translated-menu-captions-share-an-alt-letter-with-the-window` - Translated menu captions share an
  Alt letter with the window hosting the menu.
