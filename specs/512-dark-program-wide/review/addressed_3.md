# Addressed report 3 - feature 512, fix rounds 2 and 3 and the material after5

Input of this iteration: checker iteration 1 (`check_1_a.md`, `check_1_b.md`), both RETURN.

This report covers, per returned finding:
- what was measured and what was changed;
- which material shows the result;
- a regression found and fixed on the way (round 3), and the proof that the material now holds.

The earlier reports still hold for every finding not listed here:
- `addressed_1.md`: per F-nn, with the regression fixes of `ea5a9ab0`;
- `addressed_2.md`: the after2 material.

The maintainer's rules (`maintainer-rules-content-first.md`) were applied in their order: content, then speed, then
colours. Full record: `fix-log.md`, sections from *UI checker iteration 1* to the end.

## Code

Round 2 (`7707dc4e`):
- `ThemeInstallDarkCheckboxes` / `src/gui.cpp` `CreateCheckboxImagelistEx(cx, cy, glyph)`: a list view's Dark state
  image list keeps the native cell size (13 x 13 at 96 DPI, `probe/remapbench/lvstate.cpp`).
- `src/common/themes_controls.h` `ThemeIsLabelTextPixel`: the ClearType fringes of a disabled checkbox label turn
  grey with the text (F-10, saltests).
- Probes:
  - the window DC replaces a PrintWindow capture whenever it differs and holds more content;
  - `gate512.py` compares rectangles and reads `index_plugins.tsv`;
  - the live section runs in full runs.

Round 3 (this commit):
- Speed of the Dark checkboxes, root cause measured (`probe/remapbench/chkbench.cpp`, 14 checkboxes,
  `chkbench_od.out`):

  | paint path | us per checkbox |
  |---|---|
  | native paint (HEAD0) | 200-225 |
  | round 2 (`WM_PRINTCLIENT` into the window DC with the glyph clipped out) | 270-290 |
  | into a kept 32-bit DIB + one BitBlt | 156-165 |

  Round 2's DIB was kept for one exact size only, and a page's checkboxes have a dozen widths. Now every Dark radio
  and checkbox goes through the thread's DIB. The DIB only grows, and a control uses its top-left part
  (`CThemeScratch::Stride`). `ThemeRemapDisabledLabel` / `ThemeRemapPushRing` take the row length (saltests:
  stride > w equals stride = w inside, never touches the pixels right of w).
- **Regression on the way, caught by the material and fixed.** The first round 3 build handed the kept memory DC
  from control to control with the previous control's clip region and origin. Push buttons were drawn shifted and
  partly black, and checkbox labels were cut ("Save con"). Crops: `probe/round3_regression/`. Reproduced in
  `chkbench` (modes `grow` / `growrst`, `remapbench/chk_*.png`). Fix: `ThemeScratchBegin` resets the DC (clip,
  origins), `SaveDC`, clips it to w x h; `ThemeScratchEnd` `RestoreDC`. That build's material (`after4`) and
  timings (`dp3*`, `dp4*`) were discarded.
- Edit fields in Dark: when the border's rings are the whole non-client area (no scrollbar, the client inset equals
  the rings), `WM_NCPAINT` paints only the border, not the native edge under it. Pure rule
  `ThemeFieldRingsCoverEdge` + saltests.

Build: BUILD SUCCEEDED; saltests 661,241 checks / 0 failed; `check_encoding.py --strict` TOTAL 0.

## Material

| label | build | what |
|---|---|---|
| `probe/captures_before/`, `captures_before2/` | HEAD0 `a3e853aa` | the assessment's material / the content and speed baseline |
| `probe/captures_after5/` | round 3 with the DC reset (`build\tandemcommander\Debug_x64`) | full core + plug-in probes, live section included; 787 pairs with before2 |
| `probe/captures_after3/` | round 2 | kept for the comparison after3 -> after5 |
| `probe/captures_quick4/` | round 3 | the quick visual check before any timing |
| control runs (below) | HEAD0 (`h`) and fixed (`f` / `fx`) alternating in one session | inventories, `perf.tsv`, captures; `result_diag_<tag>.txt` |

## Gate `python probe/gate512.py before2 after5` -> `probe/captures_after5/gate.md`

| gate | result | settled by |
|---|---|---|
| INVENTORY (class, id, visible, text, rectangles) | **0** | - |
| MISSING / NOT DRIVEN | **0 / 0** | - |
| BLANK | 1: `ftp-dlg-connect` Default, the lower half not painted at the moment of capture (inventory identical to before2, every control visible) | control runs `pch*` / `pcf*` below |
| PERF (single pass) | 6: `core-config-alternate-viewers` / `-keyboard` / `core-dlg-changeattr` / `core-menu-left` Dark, `core-menu-help` / `core-viewer-window` Default | the control runs below |

Pixel diff after3 -> after5 (round 2 -> round 3):

| | identical | within 2 units / channel | more |
|---|---|---|---|
| core Dark | 122 | 32 | 8 |
| core Default | 155 | 0 | 8 |
| plug-ins Dark | 202 | 27 | 12 |
| plug-ins Default | 238 | 4 | 12 |

- The within-2-units ones are ClearType rounding: labels now rendered into the DIB.
- The "more" ones are the clocks of time pickers, carets, file dates in panels / Disk Map / Git Client, the drive
  menu's free space, a submenu arrow's timing and the FTP Configuration caption (active / inactive).
- Plus three partial paints: `ftp-dlg-connect` Default, `renamer-dlg` Dark (row 3 without date / time / path) and
  `core-config-external-archivers-locations` Default (the OK / Cancel / Help strip).
- The strip is settled: back-to-back `cfh0` (HEAD0) / `cffx` (fixed), `-Only config -Themes Default`, both 243 text
  pixels in the strip as before / before2 / after1 / after2. 41 of 44 captures are pixel-identical, the other 3 differ
  only by the caret.

## Findings of iteration 1 and how they were addressed

| finding | checker | what was done | where to verify |
|---|---|---|---|
| S-1 (A) / S-1 (B): `ftp-config-0-general` Dark 7.75 -> 61.93 ms; 36 windows without a control run | A, B | FTP General alternating (round 2): HEAD0 6.70 / 7.00 ms, fixed 5.51 / 7.33 ms (8 samples each), a spike in after2. Every group of B's table has a control run now (below) | `fix-log.md`; `perfcmp512.py` |
| S-2 (A): Dark pages with checkboxes slower; per-pixel remap per paint | A, B | Root cause per control and in isolation (above). Round 3: checkboxes 0.93-0.96 of HEAD0, pages 0.98 / 1.01 (`diagcmp512.py dp5h1,dp5h2 dp5f1,dp5f2`). The per-pixel remap runs only for disabled checkboxes and radios (painted rarely) | `result_diag_dp5*.txt`, `remapbench/` |
| S-3 (A): `core-ctx-panel-item` Dark slower | A, B | Round 2: perfh3 10.97 ms vs perff3 6.73 ms; the 4th runs caught the closing popup on both builds. `menu3.cpp` unchanged | `captures_perf*/inventory/perf.tsv`, `p5*` |
| C-1 (A) / C-2 (B): `core-dlg-autoconfig` Default status bar line and grip | A, B | Line #D7D7D7 + 108 grip pixels in before / before2 / after1 / after3 / after5. Back to back `lsh0` / `lsfx`: all 9 list captures pixel-identical, gate CLEAN | `captures_lsh0/`, `captures_lsfx/` |
| C-1 (B, sev 9) / N-1 (A) / F-11 (B): list-view checkbox rows 3 px wider | A, B | Native 13 x 13 cell. `core-config-hot-paths` Dark: checkbox x 246-258, icon 265-274, text from 280, as HEAD0 Dark and Default | `captures_after5/core-config-hot-paths__dark.png` |
| F-10 (A sev 3, B sev 2): ClearType fringes of a disabled label tinted | A, B | Fixed (round 2) | `captures_after5/core-state-checkbox-disabled*__dark.png`, `core-config-general-disabled__dark.png` |
| N-1 (B, sev 6): the live switch not in the material | B | after5 holds it: Code View, MD View, PictView, internal viewer, File Comparator, Git Client, Find, each `-live-0-default` -> `-live-1-dark` (-> `-live-2-default`), the View menus; `core-live-*` | `captures_after5/*-live-*` |
| N-2 (B, sev 4): the probe and the gate cannot see a missing button strip | B | The window-DC fallback whenever it differs and holds more; rectangles in the INVENTORY gate. The partial strips of after3 / after5 were found by the pixel sweep and settled by a back-to-back control (above) | `FxTruthful`, `gate512.py` |
| `core-main-cmdline-focused` / `core-main-window` Dark (B: +61 % / +26 %) | B | `diag512_paint.ps1 -Main`, 15 repaints per run, ABAB (round 2): Dark 0.98, Default 1.00; the command line 0.95 / 0.99 -> 0.93 / 0.87 ms | `result_diag_dmh*/dmf*` |
| Default core dialogs / plug-in pages / main window | B | ABAB: dialogs 0.995, plug-in pages and windows 1.004, main window 1.00, Configuration (back to back) 0.931 with 41 / 44 captures identical | `ach*/acfx*`, `pdh*/pdf*`, `cfh0/cffx` |

## Control runs of the round 3 build (HEAD0 / fixed alternating)

The control runs of the round 3 build were finished after checker iteration 2 had started. They are reported, with
the iteration's returns, in `addressed_4.md` (*Speed*, *C-1 in detail*) and in `fix-log.md`: the STRIP runs stf / sth, the
dialog runs dg, the perf pairs p5, p6 and st5.

## Severity 1-3: to the Inbox at the close (unless fixed on the way)

- The internal viewer's light row under the menu bar shows in a PrintWindow capture only; the window DC (the screen)
  is dark. A sev 2, B sev 1.
- A disabled time picker's spin keeps the enabled look (B sev 1).
- Code View / MD View do not follow a live theme switch; the window stays light until reopened. The same on HEAD0
  (`captures_before` `codeview-live-1-dark`). Sev 3.

## Not driven (owed to a person)

150 % DPI (sheet tabs F-20, checkboxes, spins, viewer menus), spin hot state, push-button hover animation.

## Notes for the checkers

- Content first, with the inventories. A partial capture is compared with its `-surface` (window DC) sibling, the
  inventory, and the back-to-back control runs before it is called a regression or an artefact.
- Speed only between runs of one session: before2 vs after5 is one pass each. The alternating runs are the
  measurement under the same conditions. Recompute with `perfcmp512.py` / `diagcmp512.py` from the probe folder.
- `gate512.py` rewrites `<after>/gate.md` in place; run it into scratch copies if you re-run it.
