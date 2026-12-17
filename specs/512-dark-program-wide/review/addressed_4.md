# Addressed report 4 - feature 512, the returns of checker iteration 2 and the material after7

Input of this iteration: checker iteration 2 (`check_2_a.md`, `check_2_b.md`), both RETURN.

This report says, per returned item:
- what was measured, with HEAD0 under the same conditions;
- what was changed in the program or in the probes;
- which material shows the result.

The earlier reports still hold for every finding not listed here: `addressed_3.md` (rounds 2 and 3, after5),
`addressed_1.md` (per F-nn), `addressed_2.md`. The maintainer's rules (`maintainer-rules-content-first.md`) were
applied in their order: content, then speed, then colours. The full record is in `fix-log.md`, from *Checker
iteration 2 returned* to the end.

## Code (commit 523ff280 and the commit of this report)

- **F-03 remaining segment (B, severity 2), fixed.** The 1-px row under a dark menu bar was cut at the client's right
  edge. A vertical scrollbar is non-client, so its 17-px column stayed light (#F0F0F0 at y 50, x 975-991).
  - New pure rule `ThemeMenuBarLineRight` in `src/common/themes_menu.h`, with 4 saltests checks: the row ends at
    the frame's inner right edge.
  - It is used by all four painters: `ThemeDarkMenuPaintBarLine` (internal viewer, File Comparator, Disk Map) and
    the `DarkMenuPaintBarLine` of Code View and MD View.
- **FTP disabled Password field shows its text in Dark (A, severity 2, also HEAD0), fixed.** The flat repaint of a
  disabled edit (`ThemeFlatDisabledEditSubclassProc`) now masks an `ES_PASSWORD` edit with its password character
  (`ThemeMaskPasswordText`, 3 saltests checks) and wipes its copy of the text.
- Build 20:43: saltests 661,248 checks, 0 failed; `check_encoding.py --strict` TOTAL 0.

## Probes and gate

- **N-2 (A, B), done.** `gate512.py` has a new gate, CONTROL.
  - For each visible child window of the captured window, present in both inventories with the same rectangle, it
    compares the edge pixels of the child's crop.
  - A child with at least 30 edges before and under half of them after fails.
  - Run on before2 -> after5, it lists exactly the returned cases: the Viewers and External Archivers Locations
    strips and the 8 buttons of `ftp-dlg-connect`, all Default.
- **The Configuration glyph check (a probe artefact found while measuring S-1).**
  - `Config-Capture` retook a capture up to 4 times when a checked checkbox had no saturated (accent) pixels.
  - The Dark mark of F-09 is neutral (#F0F0F0 on #383838), so 15 pages of every fixed Dark run were retaken 4 times
    and noted "STILL glyphless".
  - The mark is there: see the enlarged `core-config-general-checkbox-checked__dark` of after5.
  - The check now also counts light pixels inside the box.
  - The fixed build's config and states sections were twice as long on the clock (168 s vs 67 s); now they are
    equal (68 s).
- **Unpainted push buttons (C-1, C-2): `Fix-Unpainted`.** When a capture shows a visible push button with under 20
  edge pixels, the probe takes it again from the window DC without a repaint and says so in index.tsv. The proof
  that this is not a regression is below.
- `FxSettle`: after the timed repaint the capture waits until no window of the tree has a pending update region.
  It did not remove the strips (see C-1) and is kept as harmless.

## Returns of iteration 2

| item | checker | measured / done | where to verify |
|---|---|---|---|
| C-1 (A sev 9, B): OK / Cancel / Help not painted on Viewers / External Archivers Locations, Default | A, B | See *C-1 in detail* below. The same state on HEAD0 in the same mode (sth1, sth2, `before`). The window DC holds the buttons a moment later with nothing pending; Default paint time is not higher. after7 retakes such a capture from the window DC | `result_st[fh][12]_core.txt` STRIP rows; `captures_after7/gate.md` CONTROL |
| C-2 (A, B): `ftp-dlg-connect` Default lower half | A, B | The same state in a plug-in dialog: complete in after2, after3, plfxb and every HEAD0 run, partial in after5 only. after7: see the gate | `captures_after7/ftp-dlg-connect__default.png` and its note |
| S-1 (A sev 9, B): Plugins Manager +20 %, Change Attributes +14 % | A, B | ABAB per dialog and per control (`diag512_paint.ps1 -Dialogs "748,815"`, dgh1 dgf1 dgh2 dgf2), see *Speed* | `result_diag_dg*.txt` |
| S-1 (B): round 3 speed proven by one pair only | B | Two new ABAB sets: p5 (with the glyph-retake artefact on the fixed side) and p6 (fixed probe): Dark 1.006 | `perfcmp512.py p6h1,p6h2 p6f1,p6f2 dark` |
| N-2 (A, B): the gate is blind to a missing strip | A, B | CONTROL gate (above) | `gate512.py` |
| F-03 RETURN (B sev 2): 17-px light segment over the scrollbar column | B | Fixed (above). after6 / after7: no light pixel in row 50 of `core-viewer-window-surface__dark` and `peviewer-window-surface__dark`; the internal viewer's PrintWindow capture lost its light row in after6 but has it again in after7 (a PrintWindow-only row, severity 1, checker A N3A-2; the window DC is clean in both) | the two `-surface` captures |
| FTP disabled Password text (A sev 2) | A | Fixed (above): bullets in `ftp-dlg-connect__dark` | crop x 355-625, y 140-170 |

### C-1 in detail

The OK button's rectangle on the Viewers page, Default, edge pixels in each run:

| HEAD0 run | edges | fixed run | edges |
|---|---|---|---|
| before | 549 | after1 | 549 |
| before2 | 549 | after2 | 0 |
| before3 | 549 | after3 | 0 |
| cfh0 | 549 | after5 | 0 |
| cueh0 | 549 | cffx, cuefx | 549, 549 |

The General page's strip was missing in HEAD0's `before` and in `after1`.

The STRIP row is a new row of the core probe. For every Configuration page whose capture shows a dialog button
unpainted, it records:
- the button's edges in the window DC right after;
- its pending update region;
- the holder's style;
- the edges after a repaint of the button alone.

The runs used `-Only main,menus,config -Themes Default`, alternating:

| run | build | pages with an unpainted button |
|---|---|---|
| stf1 | fixed | 1 of 30 (External Archivers Locations) |
| sth1 | HEAD0 | 1 of 30 (Packers in Pack Dialog Box) |
| stf2 | fixed | 0 of 30 |
| sth2 | HEAD0 | 1 of 30 (Alternate Viewers) |
| after6 | fixed | 1 of 30 (Hot Paths) |

Every row reads the same:
- the capture has 0 edges for OK, Cancel and Help;
- the window DC a moment later has 202, 296 and 248;
- no update region is pending on the buttons or on the holder (style 0x94CC08CC, no `WS_CLIPCHILDREN`);
- the repaint of the button alone gives the same 202, 296, 248.

The paint time of the affected pages in Default is not higher on the fixed build: Viewers before2 14.48 ms vs
after5 14.18 ms; External Archivers Locations 8.61 vs 8.33 ms.

The state follows the probe's cross-process `RedrawWindow(ERASE|ALLCHILDREN)` and occurs on HEAD0 as often. The
page moves through the runs because it is timing-dependent. Every 512 subclass is Dark only, and
`ThemeApplyToDialog` is a strict no-op in Default.

after7 retakes such a capture from the window DC. Its notes and STRIP-SUMMARY rows show how many were retaken.

## Speed (alternating HEAD0 / fixed in one session)

| what | runs | result |
|---|---|---|
| Dark, config + menus + dialogs + states, 90 windows | p6h1 p6f1 p6h2 p6f2 | median ratio 1.006 (pairs 1.019 / 1.005; the same build 1.001) |
| Change Attributes (748), whole dialog, 9 repaints | dgh1 dgf1 dgh2 dgf2 | HEAD0 10.62 / 10.57 ms, fixed 11.23 / 11.00 ms = 1.05; per control 1.044 |
| Plugins Manager (815), whole dialog | dgh1 dgf1 dgh2 dgf2 | HEAD0 12.81 / 12.95 ms, fixed 13.49 / 13.37 ms = 1.04; per control 1.056 |
| Default states | st5h1 st5f1 st5h2 st5f2 | median ratio 0.873 (pairs 0.784 / 0.986) |
| Configuration Default, back to back (round 2 build) | cfh0 / cffx | 0.931 |

The largest single costs:
- the disabled checkbox of Plugins Manager: 0.23 -> 0.46 ms (the disabled-label remap);
- the disabled time pickers of Change Attributes: up to +0.23 ms (the 511 grayscale remap).

A single pass is no measurement here. The gate's PERF list of before3 -> after6 has 48 entries, 22 of them in
Default, whose code path is unchanged. HEAD0 against HEAD0 (before2 -> before3) has 120.

## Material

| label | build | what |
|---|---|---|
| `captures_before`, `before2`, `before3` | HEAD0 `a3e853aa` | the assessment's material and the baselines; before3 = 19:41 today with the current probe minus FxSettle / Fix-Unpainted |
| `captures_after7` | fixed, build 20:43 (523ff280 code) | full core + plug-in probes, live section included, the probes of this report |
| `captures_after6` | the same build | the run before Fix-Unpainted; F-03 and password checks; one unpainted strip (Hot Paths, STRIP row) |
| control runs | HEAD0 / fixed alternating | stf / sth (STRIP), dg (dialogs), p5, p6, st5 |

## Gate `python probe/gate512.py before3 after7` -> `probe/captures_after7/gate.md`

820 pairs; before3 and after7 one pass each.

| gate | result | settled by |
|---|---|---|
| INVENTORY (class, id, visible, text, rectangles) | **0** | - |
| MISSING / NOT DRIVEN | **0 / 0** | - |
| CONTROL | 1: `peviewer-config` Dark list box, edges 1848 -> 729 | The intended border change (white frame -> L1) and the keyboard-cue state: an empty list shows its dotted focus rectangle only with cues on (1450 / 1848 / 1223 by run). Every row is present (montage in the fix-log) |
| BLANK | 4 Dark crops: `core-config-panels-combo-focused-crop` / `-surface`, `core-state-button-default-focused`, `core-state-combo-droplist-focused` | before3 ran with keyboard cues on and draws the dotted focus rectangle; before2 (HEAD0, cues off) has none, like after7. The text and the controls are whole |
| BLANK | 3 Default popups: `gitclient-menu-actions`, `mdview-menu-view-sub-color-scheme`, `peviewer-menu-convert` | Only the PrintWindow capture of the native popup is partial. Its `-surface` and `-wmprint` siblings of the same run have exactly before3's edge counts (24305, 11716, 6197). Default menu code is unchanged |
| PERF (single pass) | 39: 33 Dark, 6 Default | One pass each; the ABAB pairs above are the measurement |

Dialog push buttons unpainted in the first capture and retaken from the window DC (`Fix-Unpainted`, index notes):
- `core-config-tabs`, `core-config-viewers` and `core-config-command-shell`, Default.
- `sftp-dlg-connect` Default keeps a note "1 push button unpainted, still after 3 tries". That is the 27 x 20 button
  614, which has 15 edge pixels in before3 as well: a false alarm of the detector, both builds identical.
- STRIP-SUMMARY of after7: Dark 0 / 30, Default 0 / 30 pages.

Pixel sweep after6 -> after7 (the same build, two runs): 634 identical, 15 within 2 units, 171 more. The "more" ones
are:
- the keyboard-cue state (accelerator underlines and focus rectangles: a dialog differs in 15-150 scattered pixels);
- file times and clocks (main window, renamer, Disk Map, Git Client);
- the active / inactive caption;
- the three Default popups (PrintWindow only);
- the retaken Configuration captures.

Spot checks with montages: `renamer-dlg` Dark is complete in before3, after6 and after7.

## Severity 1-3: to the Inbox at the close (unless fixed on the way)

- PE Viewer's PrintWindow capture keeps a light row under the menu bar; its window DC (the screen) is dark. Sev 1.
- A disabled time picker's spin keeps the enabled look (B sev 1).
- ClearType fringes of a disabled combo box's text (A).
- Code View / MD View do not follow a live theme switch until reopened. The same on HEAD0. Sev 3.
- Configuration > General: "Allow only one instance of Tandem Commander at once" is cut at its control's right edge
  ("... at one"), the same on HEAD0 in both themes (the dialog template's width). Sev 2.

## Not driven (owed to a person)

150 % DPI (sheet tabs F-20, checkboxes, spins, viewer menus), spin hot state, push-button hover animation.

## Notes for the checkers

- Content first, with the inventories and the CONTROL gate.
- A capture retaken from the window DC says so in its index note. Compare it with the inventory and its `-surface`
  sibling.
- Speed only between alternating runs of one session. Recompute with `perfcmp512.py` / `diagcmp512.py` from the
  probe folder.
- `gate512.py` rewrites `<after>/gate.md` in place; run it into scratch copies if you re-run it.
