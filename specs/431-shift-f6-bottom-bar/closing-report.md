# Closing report - 431-shift-f6-bottom-bar
Backlog item: prejmenovani-souboru - Bottom toolbar shows no Rename in Place (Shift+F6) when Shift is held
Outcome: closed

## What changed

- With Shift held, the bottom toolbar's F6 button is **Rename in Place**: label `RenInPlace` (8
  languages pinned by hand, each <= 15 bytes: cs `PřejmNaMístě`, sk `PremNaMieste`, de `An Ort
  umben.`, fr `RenomSurPlace`, nl `NaamTerPlaatse`, hu `HelybenÁtnev`, ro `RedenPeLoc`, es
  `CambNomEnLugar`), tooltip *Rename in Place* (the Files menu text without its key), a click runs
  `CM_QUICKRENAMEINPLACE` (the in-place edit over the focused name, as Shift+F6), greyed by
  `EnablerQuickRename` (`..`, archives, a file system without in-place rename).
- `src/toolbar4.cpp`: new bottom-bar-only button `TBBE_QUICK_RENAME_INPLACE` 99 (appended;
  `TBBE_TERMINATOR` 100), image `0xFFFF` (never on a top toolbar; the bar draws the F6 key cap, the
  same in both icon sets - no new icon file); `BottomTBData[btbsShift]` F6.
- `src/lang/texts.rc2`: `IDS_BTBTEXTS_S` sixth field.
- Help: `advwork_rename.htm`, Rename in Place table - a *Toolbar:* row.
- Found on the way: labels longer than 15 bytes are cut at a whole character (new
  `src/common/salbottombar.h`, `SalBottomBarLabelLen`, saltests) - the Spanish Ctrl+Shift F6 label
  was cut inside `ó`; `CMainToolBar::FillTII` no longer reads `ToolBarButtons[-1]` for a separator.
- Shift+F2 is not added (the maintainer's answer on the issue).

### CHANGELOG entry (no `## [Unreleased]` section in `CHANGELOG.md` - for the maintainer to add)

```text
- **The bottom toolbar did not show Rename in Place while Shift is held** (feature 431, GitHub #24).
  - **Before:** holding Shift showed an empty F6 button, so Shift+F6 (Rename in Place, new in 0.3.0) could not be found from the bar.
  - **Now:** with Shift held, F6 reads *RenInPlace* (a short label in every language), its tooltip says *Rename in Place*, and a click opens the edit box over the focused name, as Shift+F6 does; it is greyed on `..`, inside archives and where in-place rename is not available. A bottom-toolbar label too long for its button is now shortened at a whole letter (the Spanish *Cargar selección* showed a wrong character).
  - **Limitation:** the F6 column of the bar is slightly wider in every layer (the bar sizes each column to its longest label), so F7-F12 sit a little further right. Shift+F2 stays unused.
```

## Measurements (before / after, commands)

Probe `specs/431-shift-f6-bottom-bar/probe/btb431_probe.ps1` on the hidden desktop
(`tools\run_on_hidden_desktop.ps1`, commands in `fix-log.md` and `quickstart.md`):

- before (main 2e6ecaa0): `probe/result_before.txt` PASS 8 / FAIL 3 - S-F6-TEXT (0 text pixels),
  S-F6-ON (grayed, no press), S-F6-CLICK (no edit).
- after: `probe/result_after.txt` PASS 11 / FAIL 0 (English); `probe/result_after_cs.txt` PASS 11 /
  FAIL 0 (Czech, the 15-byte label). Captures in `probe/captures/`.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s).
- `build.cmd full` -> BUILD SUCCEEDED (21 modules x 8 languages); `build.cmd` after the review fix ->
  BUILD SUCCEEDED.
- saltests -> 287,720 checks, 0 failed; negative control (byte cut) -> 5 failed.
- `check_iconset.py` -> 0 problems; table rows 99 -> 100, rows with an image 85 -> 85.
- Translations: 1 gap per language, 560 DeepL characters, 0 validation failures, pins applied, 0
  re-laid-out controls, `slt --verify` byte-exact.

## Reviews (findings and what was done)

- Review 1: no MUST. SHOULD 1 (release-checklist lines) - added; SHOULD 2 (tooltip only by reading)
  - a checklist line, limit named here; NOTEs: column widths shift (named in the CHANGELOG entry),
  whole-row pins, `.slt` header version, off languages, plug-in Shift+F6 binding, the probe checks
  the command by effect - accepted; the out-of-bounds read in `FillTII` - fixed.
- Review 2 (covering the fix): no MUST, no SHOULD; NOTEs on closing work and two test limits -
  recorded.

Limits: the tooltip text and a plug-in file system panel are checked by reading only (release
checklist); the label test checks copies of the nine labels, not the shipped `.slt`.

## Owed to a person (the lines added to the release checklist)

3 lines in `manual-checks-owed-before-the-next-release`: real keyboard and mouse Shift + F6 (label,
tooltip, click, greyed cases) in both themes; an FTP/SFTP panel; the Spanish Ctrl+Shift F6 label.
Also: answer and close GitHub issue #24 (draft in `specs/431-shift-f6-bottom-bar/reply.md`); add the
CHANGELOG entry above.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Severity 3: bottom-toolbar labels cut inside a UTF-8 character (Spanish 10404 field 6) - whole
  character cut, saltests `TestBottomBarLabel431`.
- Severity 2: `CMainToolBar::FillTII` read `ToolBarButtons[-1]` for a separator - guarded (verified
  by reading and two reviews; no build shows a difference).

## New Inbox items (slug - title)

None.
