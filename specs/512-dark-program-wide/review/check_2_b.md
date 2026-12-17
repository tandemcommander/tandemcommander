# Checker report check_2_b - feature 512, iteration 2, checker B

Material judged:
- `probe/captures_before/` (the original assessment) and `probe/captures_before2/` (HEAD0, the content and speed
  baseline);
- `probe/captures_after5/` (the round 3 build, commit `0040793f`), with its inventories, `perf.tsv` and `gate.md`;
- `probe/captures_after2/` and `after3/` for the history of each finding;
- the control runs present in the probe folder: `p5h1` / `p5f1` / `p5h2` (aborted), `cfh0` / `cffx`,
  `result_diag_dp5*`, and the round 2 runs (`perf*3|4`, `sh*3|4`, `sv*`, `ach*` / `acfx*`, `pd*`, `lsh0` / `lsfx`).

I read `maintainer-rules-content-first.md` in full and applied it in its order: content, then speed, then colours.
I did not run the program, a probe or `gate512.py`. All scratch work is in `%TEMP%\c512_2B\`:
- `content.py`: per pair, the inventory compared on class, id, visible, text and rect of every child and every
  top-level window; pixel diff with its bounding box; edge density; per-control text pixels; label first / last ink
  column per Button / Static;
- `ctledge.py`: per visible child, edges before vs after, flagged below 75 %;
- `black.py`: near-black pixels inside every Dark button (the round 3 regression signature);
- `strip.py`, `stripall.py`: the OK / Cancel / Help strip of every Configuration page in 10 runs;
- pair sheets with zooms and colour sampling (PIL, WCAG 2).

Re-read before the verdict (19:33): `review/addressed_3.md` still shows `CONTROL-RUNS-PLACEHOLDER`. `fix-log.md` ends at
*Chain H interrupted by the maintainer's own copy (19:17)* (660 lines), and no new `captures_*` / `result_*` folder
exists since `p5h2`. Every proof that depends on the pending runs is therefore unproven (rules 3 and 8). It is listed
per item below.

---

## Content

How I checked (787 pairs before2 -> after5, both themes, plus the 38 live captures against `before`):
- **Inventory:** every child window of every captured window equal on class, id, visible, text **and rect**. 0
  visible children missing, added, re-texted or moved, and 0 child count differences. This agrees with `gate.md`
  INVENTORY 0. The only top-level differences:
  - `SysShadow` windows of the owner-drawn Dark popups;
  - the converted viewer / File Comparator / Disk Map popups being narrower (F-03);
  - `core-menu-files-viewwith(-parent)` Dark counting 2 `PopupMenuClass` windows (popup timing).

  I checked every converted popup for items: all items, shortcuts, checks, radios and arrows are present
  (`core-viewer-menu-view` 205 -> 192 px high: 7 items + 5 separators in both; Convert: 37 items, 1 column).
- **Per-control text pixels and edges:** 587 controls lost more than 15 % of their text-like pixels. 573 of them are
  Dark colour changes the findings asked for:
  - white / #9B9B9B borders -> L1;
  - accent glyphs -> #383838 / #969696;
  - light spins / scrollbars / chips -> dark.

  The edge check flagged 29 controls. The 13 Dark ones are colour changes, looked at side by side:
  - Appearance spin, Change Drive strip, DB Viewer rebar and grid;
  - File Comparator toolbar, PE Viewer / SFTP list frames;
  - PictView Zoom OK (keyboard-cue focus rectangle).

  The 16 Default ones are the three losses below.
- **Label ends:** 47 Button / Static labels with a changed first or last ink column. The causes:
  - group-box frames now below the ink threshold (L1 #555555);
  - disabled checkbox glyphs now #969696;
  - *Find Now* / *Rename* rings;
  - the Default losses below.

  No checkbox or radio label lost its end. *Allow only one instance of Tandem Commander at one time* ends at the
  same column as HEAD0.
- **Live switch** (`*-live-*`, against `before`, which is HEAD0):
  - Code View, MD View and PictView live captures are pixel-identical to HEAD0;
  - `-live-2-default` equals `-live-0-default` for every window, so nothing is left behind after the switch back
    (G1);
  - Internal viewer, File Comparator, Find and Git Client gained dark menu bars / glyphs, with the same content.

### C-1 (severity 9, not proven to be an artefact) Default Configuration: OK / Cancel / Help not painted on *Viewers* and *External Archivers Locations*
- Where:
  - `captures_after5/core-config-viewers__default.png`: OK, Cancel, Help (ids 5 / 2 / 9, rects 446..685 x 712..735)
    and the size grip (ScrollBar 10) are missing: 0 text pixels, 0 edges; before2 has 467 / 552 / 502 edges;
  - `core-config-external-archivers-locations__default.png`: Cancel, Help and the grip are missing; OK is present
    (100 of 241 strip text pixels).
  - The inventory has all of them visible with the same rects.
- History of the strip (text pixels in 446..685 x 712..735; 241 = whole):

  | page (Default) | before | before2 | after1 | after2 | after3 | **after5** | cueh0 | cuefx | cfh0 | cffx |
  |---|---|---|---|---|---|---|---|---|---|---|
  | viewers | 241 | 241 | 241 | 0 | 0 | **0** | 241 | 241 | 241 | 241 |
  | external-archivers-locations | 241 | 241 | 241 | 241 | 0 | **100** | 241 | 241 | 241 | 241 |
  | (HEAD0 runs miss the strip on other pages: before - general, colors, command-shell; before2 - history, language, tree-view; cueh0 - confirmations, tree-view) | | | | | | | | | | |

- Why it is not proven (rule 3):
  - **Second method.** Since round 2 the probe replaces the PrintWindow frame with the window DC whenever the two
    differ and the window DC holds more content (`FxTruthful`: `diff > 0 && b > a`). after5 has **no** window-DC
    note on either page, so the window DC lacked the buttons at the same moment. The second method does not show
    the content. It agrees with the loss.
  - **HEAD0 under the same conditions.** The settling runs `cfh0` / `cffx` are `-Only config -Themes Default`:
    Configuration opened in a fresh instance. after5 is a full run, with the main and menus sections first. No HEAD0
    full Default run exists with the round 2 probe. The HEAD0 runs that miss strips (before, before2, cueh0) used
    the old 1 % rule, which a missing strip cannot trigger.
  - `core-config-viewers` Default is in neither `gate.md` (BLANK ratio about 1, INVENTORY 0) nor `addressed_3.md`.
    It was missed. In after2 / after3 it was accepted only through `cuefx`.
- Likely mechanism (code read, not measured): `Whole()` calls `FxMeasure`, a synchronous `RedrawWindow(INVALIDATE |
  ERASE | FRAME | ALLCHILDREN | UPDATENOW)` from a worker thread. It does this right before *every* PrintWindow,
  including the "two equal captures" loop of `Dialog-Bitmap`. So each capture races a repaint the probe itself
  started, and both capture methods read the same half-painted moment. The rate is about 2 pages per run on HEAD0
  and on the fixed build alike. That makes an artefact plausible, but it has not been measured (rule 3).
- Proposal: settle it under the same conditions. Run HEAD0 and the fixed build alternately (ABAB), full core runs in
  Default (or at least `main,menus,config`). Then do one of:
  - capture after the timed repaint has completed, with a pause before the PrintWindow / window DC pair;
  - capture with `FxMeasure` kept out of the capture loop.

  Then compare the strip on every page. If the fixed build still misses strips more often than HEAD0, it is a
  defect.

### C-2 (severity 9, unproven) FTP *Connect to FTP Server* (Default): the lower half is not painted
- Where: `captures_after5/ftp-dlg-connect__default.png`. The following have 0 edges in after5 (before2: 232-929
  each):
  - *Password* label and field: shown as a light ghost;
  - *Save password*, *it is not secure*;
  - *Advanced...* and the field next to it;
  - *New... / Rename... / Remove...*;
  - *Connect / Close / Cancel / Help*.

  It is the gate's one BLANK row (edges 0.58). The inventory is identical.
- Evidence so far:
  - before2, after2, after3, `plh0b` and `plfxb` (an earlier fixed build) are complete;
  - the capture has no second method (`ftp-dlg-connect` has no `-surface` capture);
  - `addressed_3.md` says the row is "settled by control runs `pch*` / `pcf*` below". Those runs do not exist:
    the section is a placeholder, and there is no `captures_pc*`.
- Status: unproven -> severity 9 by rule 1-3.
- Proposal: run the back-to-back HEAD0 / fixed control of this dialog (`-Only` the FTP dialogs, Default, twice
  each) with a window-DC capture next to it.

### Not a loss against the baseline (noted)
- `renamer-dlg` Dark (after5): the third preview row (*two.txt*) has no Date / Time / Path.
  - before2 (HEAD0) Dark shows the preview **empty**, so the baseline holds less;
  - after3 and Default after5 are complete;
  - the list is filled after the dialog opens.
- The Default captures `core-config-history` / `-language` / `-tree-view` and `core-menu-files` (*Exit*): after5
  holds **more** than before2, because before2 was the partial one.

---

## Speed

`gate.md` PERF: 6 rows (single pass). Whole-run medians after5 / before2 (my computation, samples > 0.5 ms):

| group | windows | median | p10-p90 |
|---|---|---|---|
| core Dark | 111 | 0.992 | 0.85-1.10 |
| core Default | 112 | 0.998 | 0.92-1.07 |
| plug-ins Dark | 27 | 0.814 | 0.66-0.93 |
| plug-ins Default | 29 | 0.971 | 0.90-1.06 |

Control runs of the **round 3 build** that exist (recomputed with `perfcmp512.py` / `diagcmp512.py`):
- `p5h1` / `p5f1` (one pair, core Dark config + menus + dialogs + states, 92 windows): 1.009. With before2 and the
  aborted `p5h2` as extra HEAD0 samples and after5 as an extra fixed sample: median fixed / HEAD0 **0.999**
  (91 windows).
- `diagcmp512.py dp5h1,dp5h2 dp5f1,dp5f2` (ABAB):
  - pages: General Dark 0.982, Panels Dark 1.012, Default 0.993 / 0.992;
  - checkboxes per control 0.19-0.31 ms on both builds.
- `cfh0` / `cffx` (one pair, Default Configuration, 34 windows): 0.931.

Gate rows against these:

| window | before2 | after5 | other HEAD0 | other fixed | verdict |
|---|---|---|---|---|---|
| core-config-alternate-viewers dark | 9.10 | 10.21 | p5h1 9.64, p5h2 9.39 | p5f1 9.52 | settled |
| core-config-keyboard dark | 6.73 | 7.98 | 7.11, 7.70 | 7.45 | settled (+5 %) |
| core-dlg-changeattr dark | 10.33 | 11.76 | 9.95, (15.67 under load) | 10.88 | fixed mean 11.32 vs HEAD0 median 10.33 = +9.6 %, +0.99 ms - at the threshold; one pair |
| core-menu-left dark | 6.16 | 7.46 | 7.61, 6.57 | 5.90 | settled |
| core-viewer-window default | 3.12 | 4.22 | svh1 4.22, svh2 3.80 | (round 2: 5.36, 3.63) | within HEAD0's own spread; no round 3 control |
| **core-menu-help default** | 5.53 | 7.45 | - | after3 5.41 | **no control run** |

Also over the threshold in the round 3 data, not in the gate:
- `core-state-checkbox-indeterminate` Dark: fixed 10.49 / 12.62 vs HEAD0 10.26 / 10.04. Every fixed sample is above
  every HEAD0 sample: +14 % mean, +1.4 ms (best-of +4.5 %).
- `core-dlg-pluginsmgr` Dark: fixed 13.16 / 15.30 vs HEAD0 12.05 / 12.73 (20.17 under load): +12 % mean, +1.5 ms
  (best-of +9 %, +1.1 ms). It was flagged in iteration 1 as well.

### S-1 (severity 9 by the performance rule, unproven - blocks until the pending runs land) The round 3 build has no complete alternating proof
- What exists for round 3:
  - one HEAD0 / fixed pair of the core in Dark;
  - one pair of Default Configuration;
  - the ABAB diag of two pages.
- The ABAB repetition (`p5h2` / `p5f2`) was aborted by the maintainer's own copy. `addressed_3.md` *Control runs of
  the round 3 build* is still a placeholder.
- Round 3 changed the paint path of **every** Dark radio and checkbox (the kept DIB) and the edit `WM_NCPAINT`. The
  round 2 control runs of the plug-in sheets, plug-in windows, main window, viewer and states measured a different
  paint path, so they do not cover round 3.
- Not proven for round 3:
  - plug-in sheets and windows, Dark and Default;
  - the main window;
  - the states section (second pair);
  - `core-menu-help` Default (+35 %, +1.9 ms, single pass);
  - `core-state-checkbox-indeterminate`, `core-dlg-pluginsmgr` and `core-dlg-changeattr` Dark (above, one pair
    each).
- The data I have does **not** show a regression pattern:
  - the core Dark median is 0.999 over three HEAD0 and two fixed samples;
  - plug-ins in Dark are faster in the single pass;
  - Default is unchanged in the medians.

  It is still not the measurement under the same conditions that the performance gate requires.
- Proposal:
  - finish chain H: `p5h2` / `p5f2` for the core in both themes, and an ABAB of `sheets,filecomp,gitclient` and of
    `main,viewer,states` in both themes;
  - for the three Dark windows above, a `diag512_paint.ps1 -Detail` ABAB;
  - write the numbers into `addressed_3.md`.

---

## Findings F-01 .. F-35

Method per finding: original capture vs after5, colours sampled. For findings whose captures are identical to
after2 (the I1 menus and most I3 windows: 221 of 242 plug-in / viewer Dark captures identical after2 -> after5, the
rest only data / caption / wallpaper), I re-sampled the key pixel.

### Package I1
- **F-01 DONE.** `codeview-menu-view-surface` Dark arrow column:
  - #000000 drops by 16 px;
  - the arrows are #F0F0F0 (12.08:1); selected row #FFFFFF on #264F78 (8.50:1).
- **F-02 DONE.** Row y 50, light pixels before2 -> after5:
  - `codeview-window(-surface)` 984 -> 0, #2D2D2D;
  - `mdview-window(-surface)` 984 -> 0;
  - `filecomp-window-surface` and `diskmap-window-surface` 984 -> 0.
- **F-03 RETURN (severity 2).**
  - Done: the bars are #2D2D2D and the popups dark with all items (above).
  - Still wrong:
    - Where: the internal viewer and PE Viewer, **on screen**.
    - Measured: #F0F0F0 at y 50, x 975-991, a 17-px light segment over the vertical scrollbar column on the face
      #2D2D2D (12.08:1).
    - Captures: `core-viewer-window-surface__dark`, `peviewer-window-surface__dark` (window DC) and
      `intviewer-live-1-dark__dark`.
    - History: present in after1, after2, after3 and after5. Iteration 1 counted only full-width rows and missed it.
    - File Comparator and Disk Map are clean.
  - The PrintWindow capture still has the whole 984-px row (N-3 of iteration 1).
  - Proposal: extend the row repaint across the scrollbar column (the window's full client width, not the view's).
- **F-04 DONE** (popups identical to after2: separator #1A1A1A over #464646).
- **F-05 DONE.** *Show Remote Branches* glyph #383838 / #969696 / #F0F0F0, unchanged since after2.
- **F-06 inbox confirmed.** The native popup frame #A0A0A0 (228 px in `codeview-menu-view-surface`) is unchanged.

### Package I2
- **F-07 DONE.** `core-config-confirmations` Dark:
  - the black strip is gone;
  - checked and unchecked glyphs on every row (zoom), with the states as Default.
- **F-08 DONE.** Change Drive strip:
  - chips #2D2D2D on #383838, light letters on on-chips, grey letters on the separator strip;
  - strip frame #555555.
- **F-09 DONE.** `core-config-general-checkbox-checked`: #60CDFF 153 -> 0 px; fill #383838, border #969696, mark
  #F0F0F0.
  - Scan of all after5 Dark captures for #60CDFF: only the Configuration tree's 444-px focus frame (F-22, inbox).
  - Also unchanged since HEAD0: about 25 px of ClearType in selected combo text (Copy / Move / Change Dir / File
    Comparator - F-21).
- **F-10 DONE** (was RETURN in iteration 1). Pixels brighter than #969696, before2 -> after2 -> after5:

  | label | before2 | after2 | after5 |
  |---|---|---|---|
  | *Execute through shell* | 257 | 195 | **0** |
  | *Submenu* | 112 | 89 | **0** |
  | FTP *Save password* | 168 | 123 | **0** |
  | Packers *Support long names* | 230 | 178 | **0** |
  | Change Dir *Send path directly to plugin* | 320 | 250 | **0** |
  | SFTP *Save password* | 168 | 123 | **0** |

  The brightest pixel is #969696 (4.66:1). The labels are whole and readable at 3x zoom.
- **F-11 DONE** (iteration 1 C-1, severity 9, fixed). `core-config-hot-paths` row y 141-155, ink segments:
  - Dark after5: glyph 246-258, icon 266-273, text 280-296;
  - Dark before2: the same;
  - Default before2 / after5: 246-258 / 265-274 / 280-296.

  `core-list-import-groups` Dark keeps "...server **typ…**" as HEAD0 does.
- **F-12 DONE.**
  - General edit rest #9B9B9B -> #555555; focused #FFFFFF -> #969696 (crop column 8, after3 = after5).
  - Panels combo rest #9B9B9B -> #555555, focused #969696.
  - The round 3 border rule (`ThemeFieldRingsCoverEdge`) left the inner ring #383838, and the client is unchanged.
- **F-13 DONE.** Tree, list boxes and drive strips: outer #555555, inner #383838. PE Viewer and SFTP lists:
  white -> L1.
- **F-14 DONE.** `core-state-spin-rest`: #FAFAFA / #ABADB3 -> #383838 348 px / #555555, arrows #F0F0F0. The hot
  state is NOT DRIVEN (owed).
- **F-15 DONE.** Find Advanced and Change Attributes pickers: one flat glyph, no doubled digits (zoom). The disabled
  date reads #969696.
- **F-16 DONE.** The probe's GROUP rows show #555555 1.85:1 on all 11 pages; my crops agree.
- **F-17 DONE.** General *Notify me only* combo: border #404040 -> #464646, face #333333 -> #2D2D2D.
- **F-18 DONE.** `core-state-button-default`: #FFFFFF / #E5E5E5 -> #969696 91 px / #898989 65 px; rest #555555.
  - Round 3 regression check: 721 Dark buttons scanned for near-black pixels before2 -> after5. The only
    difference is PictView's colour swatch (its content, a dark colour sample).
- **F-19 DONE.** Appearance *Font ▸*, Copy *Options ▾*, PictView colour buttons: flat with an L1 / L2 outline, no
  bevel.
- **F-20 DONE by code** at 96 DPI (the strips are unchanged). 150 % is NOT DRIVEN and owed to a person.
- **F-21 limit, F-22 inbox, F-23 inbox: confirmed.**
  - #0078D7 text selection is unchanged;
  - the tree focus frame (#60CDFF, 444 px) and the list-view #2D4960 selections are unchanged;
  - the Colors samples are unchanged.
- **F-24 artefact confirmed.** `core-live-config-to-dark` after5 shows the same half-switched dialog as before2 on
  HEAD0. It is unreachable by a user, because Configuration is modal.

### Package I3
- **F-25 DONE.** DB Viewer: #B6BED2 -> #264F78 947 px.
- **F-26 DONE.** DB Viewer: #F0F0F0 / #E3E3E3 / #A0A0A0 / #696969 -> track #171717 26700 px, pair #1A1A1A /
  #464646.
- **F-27 DONE.** Disk Map path bar dark (unchanged since after2 apart from the date text).
- **F-28 DONE.** Registry search status bar on the face (unchanged since after2).
- **F-29 DONE.** DB Viewer glyphs light (unchanged).
- **F-30 DONE.** Undelete: #F0F0F0 10854 -> 2181 px, scrollbar #171717 9351 px.
- **F-31 DONE.** Renamer *New Name*: #6D6D6D -> #969696 (3.96:1 on #383838); Original Name light.
- **F-32 artefact, F-33 inbox, F-34 artefact, F-35 next item: confirmed.** F-35: `filecomp-config-1/2` Dark are
  still NOT DRIVEN.

### Iteration 1 items (both checkers), verified

| item | verdict |
|---|---|
| B C-1 / A N-1 / B F-11: list checkbox cells 3 px wider (sev 9) | **DONE**: the geometry equals HEAD0 Dark and Default (F-11) |
| A C-1 / B C-2: `core-dlg-autoconfig` Default status bar | **DONE**: line #D7D7D7 at y 292 in before2, after3 and after5; back-to-back `lsh0` / `lsfx` identical |
| A S-1 / B S-1: `ftp-config-0-general` Dark 61.93 ms | **DONE**: after5 4.88 ms; round 2 ABAB HEAD0 6.70 / 7.00, fixed 5.51 / 7.33 |
| B S-1: the remaining 36 windows without a control | partly: covered for round 2 by the chain E runs; round 3 lacks them (S-1 above) |
| A S-2: checkbox pages slower, per-pixel remap per paint | **DONE** for General / Panels (diag ABAB 0.98 / 1.01, checkboxes 0.19-0.31 ms on both). `core-dlg-pluginsmgr` is still +12 % on one pair (S-1) |
| A S-3: `core-ctx-panel-item` Dark | **DONE**: p5h1 7.38 vs p5f1 7.44, before2 6.29 vs after5 6.24 |
| B C-1 panels-combo-focused | **DONE**: 12.45 / 12.95 / 12.91 HEAD0 vs 12.65 / 12.62 fixed |
| A F-10 / B F-10 | **DONE** |
| B N-1: live switch not captured (sev 6) | **DONE**: 38 live captures in after5. Content equals HEAD0; nothing left after the switch back |
| B N-2: probe and gate blind to a missing strip (sev 4) | **RETURN, severity 4**: see N-2 below |
| B N-3: viewer light row in PrintWindow (sev 1) | still present (984 px). Inbox, as listed in `addressed_3.md` |
| B N-4: disabled time picker / spin keeps the enabled look (sev 1) | still present: Find Advanced *At least* / *At most* disabled spins, #383838 with light arrows. Inbox |
| B `core-main-*` Dark | after5 15.82 vs 20.83 / 16.19 vs 15.64; diag ABAB 0.98 (round 2). Round 3 not re-measured (S-1) |

---

## Default

- 353 of 395 Default pairs are pixel-identical to before2. I classified the other 42 from bounding boxes and zooms:
  - clocks in the time pickers;
  - carets;
  - the viewer caption (active / inactive);
  - the submenu arrow of a popup's last item;
  - HEAD0's own partial captures: `core-menu-files` without *Exit*, the strips of history / language / tree-view;
  - fixture dates and free space (panels, Disk Map, Git Client, Undelete, Renamer).
- Not a drawing change, except the three open losses: **C-1** (Viewers and External Archivers Locations strips) and
  **C-2** (FTP Connect lower half). They are unproven, and they block G1 until settled.
- Default timing is unchanged in the medians (0.998 core, 0.971 plug-ins). `core-menu-help` has no control (S-1).

---

## New defects

### N-2 (RETURN of iteration 1, severity 4) The gates still cannot see a missing button strip
- Where: `captures_after5/gate.md`. It does not list `core-config-viewers` Default, which has no OK / Cancel / Help
  (C-1):
  - BLANK: the edge ratio stays near 1;
  - INVENTORY: equal, because the buttons exist and are visible.

  `addressed_3.md` found only External Archivers Locations, through a manual pixel sweep.
- What changed since iteration 1: the probe prefers the window DC and the gate compares rects. Neither helps when
  both methods lack the strip.
- Proposal (as in iteration 1): a per-control ink / edge gate. Every visible child's rect from the inventory must
  hold at least about 70 % of before's edges. `ctledge.py` in my scratch folder does this in 40 lines, and it found
  all three losses of this report.

### N-5 (severity 2, Inbox) Internal viewer / PE Viewer: a 17-px light segment under the menu bar on screen
- This is the remaining part of F-03, listed there. Window DC `core-viewer-window-surface__dark` and
  `peviewer-window-surface__dark`: #F0F0F0 at y 50, x 975-991. It is also in `intviewer-live-1-dark`.

### Known, severity 3 (Inbox): Code View / MD View do not follow a live switch
- `codeview-live-1-dark` / `mdview-live-1-dark` are pixel-identical to HEAD0's light window.
- Already listed in `addressed_3.md`.

No other regression found:
- no clipping, label cut, shifted or black push button;
- no wrong colour in after5 against after3, which differs from after5 only by ClearType rounding (within 2 units)
  and by data;
- the round 3 regression (`round3_regression/`) is gone in every control kind drawn through the kept DIB:
  - push buttons: 721 scanned, no black;
  - enabled and disabled checkboxes: label ends equal to HEAD0, disabled labels flat #969696;
  - radios: Find Advanced, General Recycle Bin.

---

Summary:
- **Content losses:** two, not proven to be artefacts, each severity 9 by the rules.
  - C-1: Default Configuration *Viewers* without OK / Cancel / Help (missed by the gate and the report) and
    *External Archivers Locations* without Cancel / Help. In both, the window DC agrees with the loss, and the
    settling runs are not under the same conditions.
  - C-2: FTP *Connect* Default lower half. Its control runs `pch*` / `pcf*` do not exist.
  - The child inventory is clean in all 787 pairs.
- **Speed:** S-1, unproven for the round 3 build. There is one alternating pair; the ABAB chain was aborted and
  its section is a placeholder. The data show no pattern (core Dark 0.999, Default 0.998), but `core-menu-help`
  Default, `core-state-checkbox-indeterminate`, `core-dlg-pluginsmgr` and `core-dlg-changeattr` Dark are at or over
  the threshold on single pairs.
- **Colours:** DONE 25 (F-01, F-02, F-04, F-05, F-07 to F-20, F-25 to F-31); RETURN 1 (F-03, severity 2);
  statuses confirmed 9 (F-06, F-21 to F-24, F-32 to F-35).
- **Default:** unchanged apart from C-1 / C-2.
- **New defects:** N-2 returned (severity 4), N-5 (severity 2), N-3 / N-4 (severity 1) and the Code View / MD View
  live switch (severity 3) for the Inbox.
- **Blocking:** C-1, C-2, S-1, N-2.

ITERATION RETURN (4 findings of severity 4+)
