# 462 - fix log

Running record of the work on feature 462 (Git Client tabs: restored in order, *New Tab* always last,
drag and drop; additions of 2026-12-11: cut text in *File Status*, Git terminology of the translations).

## 2026-12-11 - analysis (measured by reading the code; the probe measures it on the build)

- **Persistence** (the maintainer's "verify"): `OpenTabs` (UTF-8 top levels joined by `\n`) is set in
  memory at every open / close / destroy of a tab (`SaveOpenTabs`) and written to
  `HKCU\Software\Tandem Commander\Settings\Plugins Configuration\GITCLIENT` by the plug-in's unload /
  the program's configuration save (when *Save configuration on exit* is on). It restores every tab -
  the probe rows REOPEN-WINDOW, STORED and RESTART measure it on the build before and after.
- **Defect 1 - *New Tab* leftmost**: the window opened for a folder outside a repository creates the
  page first at `Page.Pos = 0`; the restores of the last session arrive later and are `push_back`ed
  behind it. Root cause: the page's position was a stored index that later tabs never moved.
- **Defect 2 (found on the way, severity 4: the order the user left is lost)**: the restores are
  looked up in parallel on workers (`GcAsync`) and each tab is appended when its lookup ends - a slow
  repository (network share, big index) comes back later and lands at the end. Fixed in this feature.
- **Design**: the page is always at `Tabs.size()` (`PagePos()`, the stored `Page.Pos` removed); a
  restored tab carries its rank in the saved list and is inserted by `SalGitRestoreInsertAt`; the
  active tab is saved (`OpenTabsActive`) and restored (`SalGitRestorePlace`, fallback the leftmost
  restored tab); drag and drop in `CGcTabs` with a live slot preview (`SalGitDragSlot`, hysteresis at
  the neighbour's middle), `WM_GC_TABMOVE` to the frame; Ctrl+Shift+PgUp / PgDn and the tab menu's
  *Move Tab Left / Right* (`SalGitTabMoveTarget`).

## 2026-12-11 - implementation

- Pure rules in `src/common/salgitpage.h`, checks in `src/saltests/git452_tests.inc`
  (`TestGitPageLast462`, `TestGitRestoreOrder462` - all 120 arrival orders of five restores give the
  saved order, negative control: the old append gives another order; `TestGitRestorePlace462`,
  `TestGitDragSlot462` - with a random-width property: a sweep never flips back at a fixed x;
  `TestGitTabMove462`). saltests: 657662 checks, 0 failed (before: 657597).
- Debug build: BUILD SUCCEEDED. Build before the change preserved in
  `build/tandemcommander/Debug_x64_before462` for the negative control.
- `inventory.py` (452) learned the key names PgUp / PgDn (`VK_PRIOR` / `VK_NEXT`): after
  `probe/inventory_after.md` 143 commands, 56 shortcuts, 0 failures (before `inventory_before.md`:
  141 / 54, 0 failures); negative control - the tree with the Ctrl+Shift+PgUp accelerator removed:
  `FAIL shortcut Ctrl+Shift+PgUp of CM_MOVETABLEFT (IDS_M_MOVETABLEFT): no accelerator`.
- `PRIVACY.md`: the stored tabs now say "their folders in the order of the tab strip and which of
  them was active" (`OpenTabsActive` follows *Save history* and *Clear History* like `OpenTabs`).

## 2026-12-11 - additions of the maintainer

- FR-018 (*File Status* text cut off) and FR-019 (Git terminology of all translations) added to the
  spec; T017 / T018.
- FR-019: one reviewer agent per enabled language (cs, sk, de, fr, nl, es, hu, ro) got the table
  id / symbol / English / current / origin / pinned of all 877 rows and returns a glossary and the
  changed rows as pins.
- FR-019 results: pins cs 176, sk 180, de 159, fr 194, nl 209, es 187, hu 291, ro 241 (glossaries in
  `translations/<language>.md`, the note `_feature_462` of `translations/ui-overrides.json`);
  `apply_pins` validation (placeholders, `\t` suffixes, `\n`, `&` count, ellipsis incl. U+2026, bare
  quotes) 0 failures; merge 0 validation failures (216 DeepL characters for the two new rows);
  `translate.slt --verify` 306 files byte-exact; `build.cmd full` BUILD SUCCEEDED.
- `probe/terms_check.py`: 8 languages, all 3199 `gitclient` pins of `ui-overrides.json` are the text
  of their `.slt` row, 0 literal terms, the auto-stash name English everywhere. Negative control: the
  `.slt` of HEAD before 462 -> 1857 findings (literal terms, stash name, pins not applied).
- Access keys: the review's pins and the merge's bundle-wide accelerator dedupe made new clashes, so
  `probe/menu_keys.py` (a statement parser of the menus built in `gitclient/*.cpp` with branch paths;
  `CGcForm` dialogs page by page) got a `--suggest` solver; solver -> pins -> merge converged in round
  3. 19 English access keys moved in `lang/lang.rc2` (14 menu items, 5 dialog labels; no probe or test
  quotes the old texts). `probe/menu_keys_after.txt`: 61 menus / dialogs, 396 items, English + 8
  languages, 0 clashes. Negative control: the English tree before had 20 menu and 5 dialog clashes.

## 2026-12-11 - FR-018: cut headers of *File Status* (T017)

- Reproduced on the hidden desktop (120 DPI) with the Czech UI: "Připravené soubory (…" and
  "Nepřipravené soubory (…" at every width (1400 / 1000 / 800 / 640 px), also with plenty of room.
- A temporary trace in `CGcBand::Relayout` / `Paint` (removed) showed the label rectangle equals the
  `GetTextExtentPoint32W` width exactly (e.g. 161 px for "Připravené soubory (1)"). A GDI experiment:
  `DrawTextW` with `DT_END_ELLIPSIS` shortens **bold** Segoe UI at heights <= -13 (125 % and more)
  for some strings unless the rectangle is 1 px wider than that extent; normal and semibold weights
  and 96 DPI need nothing. Root cause: DrawText's ellipsis test is stricter than the measure every
  layout of the window uses (`GcTextWidth`).
- Fix in one place, `GcText` (`gcui.cpp`): when the text fits by `GetTextExtentPoint32W`, the ellipsis
  flags are dropped (the text is drawn whole, still clipped to its rectangle); text that does not fit
  is shortened as before. Every caller of the window benefits (tabs, bands, lists, toolbar labels);
  the direct `DrawTextW` callers were checked: the menus never ellipsize, the edit placeholder is
  sized by its control, not by a measure.
- Probe row STATUS-HEADER (probe462 run 4): the band of each list is shot with `PrintWindow` and the
  end of the label's ink is classified - a whole label ends with ")" (ink up to the text's top), a
  shortened one with "..." (ink only near the baseline). Negative control (the build before 462,
  `probe/result_before_header.txt`, shots `probe/shots_before_header/`): FAIL, all 8 labels
  "shortened (end top at 0.69 of the height)". After: PASS, all 8 "whole (end top at 0.00)".

## 2026-12-11 - the probe and DPI (found on the way, a probe defect)

- The first after-run failed DRAG-CLICK: the click meant for delta activated bravo. A trace showed
  the strip received x = 360 for a press the probe sent at x = 288: the probe (DPI-unaware
  PowerShell) sent mouse messages to a per-monitor-aware window and Windows scaled their coordinates
  by 1.25 at 120 DPI. The drag rows had passed only because their targets scaled the same way. Fix:
  the probe makes itself per-monitor aware (`[Tc462]::PerMonitorAware()`) before it starts. Product
  code unchanged; the before-run's drag rows fail anyway (no item-rect seam before 462).

## 2026-12-11 - verification (T014)

- saltests: 657662 checks, 0 failed.
- `probe/result_after.txt` (probe462 `-HeaderRun`, Debug after 462): 26 PASS rows (17 feature
  rows, bug reports, leaks and exit of 4 runs), 0 FAIL, 1 NOT DRIVEN (MOUSE-REAL: a real pointer,
  menus in Light / Dark / High Contrast - a person check); registry restored identical (SHA-256
  before = after); 0 new bug reports; no leaks in 4 runs.
- `probe/result_before.txt` (the same probe on the build before 462): 15 FAIL rows - PAGE-LAST-RESTORE
  (page index 0, order NewTab,bravo,alpha,charlie), ORDER-SLOW, NEWTAB-ROUTE, all DRAG / KEYS rows,
  REOPEN-WINDOW, STORED (`OpenTabsActive` absent), RESTART (the four tabs back, but in another order),
  ACTIVE-RESTORED, ACTIVE-FALLBACK. The persistence itself already worked: all tabs came back.
- clang-format 17 (the VS 2022 one): 0 findings in every changed source.

## 2026-12-11 - independent refute-first review (T015)

One reviewer agent, read-only, given the code and not my conclusions. No finding of severity >= 6;
all fixed here (rule of 2026-11-06), each with a check:

1. (5) The start's own folder that is a saved tab too (the panel at a repository's root) is not
   restored but opened by its interactive route; ending after every restore (a trust question, a big
   index) it got no rank and was appended - the order saved for good as A,B,D,E,C. Fix: the frame
   keeps the saved tabs the start opens itself (`MentionedRestores`); such a tab keeps its rank once
   (`TakeMentioned`). Driven only by timing - covered by the reasoning and by ORDER-SLOW's rule.
2. (4) A drag cancelled by a change of the items (`Relayout`) or by a capture loss left the button's
   release to the click code: over a close box it closed that tab. Fix: `SwallowUp` there too (the
   next press resets it).
3. (2-3) The drop posted strip indices; a restore queued before it shifted them and another tab
   moved. Fix: the drop is sent (`SendMessageW`), handled against the items shown.
4. (3) A press that moved past the drag distance and was released at its own place did nothing.
   Fix: dropped at its own slot = a click (`GCN_TAB_SELECT`). Probe row DRAG-BACK.
5. (2) The awaited active tab of the last session could replace the start page under a box opened
   from that page. Fix: its restore end waits (`WhenNoModal`) like a route's (455 MUST-1).
6. (2) A window opened for a folder outside a repository saved `OpenTabsActive = -1` at the first
   restore (no tab chosen yet). Fix: `SessionActive` (the saved one) while no tab is chosen.
7. (2) Ranks did not follow drags: a tab of this session dragged before the restored ones made later
   restores land in front of it. Fix: `SalGitRestoreInsertAt` inserts after the last ranked tab, not
   before the first unranked one (saltests: `{-1,0,1}` + rank 2 -> 3, the old rule gave 0).
8. (1-2) Esc while a tab was pressed but not dragged also did Esc's own action (closed the active
   page). Fix: `CancelDrag` ends a press too. Probe row PRESS-ESC.
9. (1-2) `GcText` measured with `GetTextExtentPoint32W`; for complex scripts DrawText's shaping may
   be wider - clipped without an ellipsis. Fix: measure with `DrawTextW(DT_CALCRECT)` (the same
   shaping as the drawing; equal to the extent for the cut headers, so STATUS-HEADER still measures
   the fix).
10. Tests: `SalGitMovedIndex` was dead (the frame remaps `Active` by id) - removed with its checks.

saltests after: 657662 checks, 0 failed (3 checks removed with the helper, 3 added). The build
before the review fixes is kept as `build/tandemcommander/Debug_x64_prereview462` - the negative
control of DRAG-BACK / PRESS-ESC.

## 2026-12-11 - committed with the GUI runs owed

Committed at the maintainer's request while the installed Tandem Commander ran (the probes refuse
then: they share its registry key). Owed on this commit's build, on the hidden desktop:
probe462 `-HeaderRun` -> `probe/result_after.txt` again (with DRAG-BACK / PRESS-ESC), the two new rows
on `Debug_x64_prereview462` (negative control), and `probe/run_regressions.ps1` (452 light / dark,
459, 460). The result before the review fixes (26 PASS / 0 FAIL) is the `result_after.txt` of this
commit.
