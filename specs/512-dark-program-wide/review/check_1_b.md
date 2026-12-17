# Checker report 1-B - feature 512, iteration 1

Checker B (role e). Material judged: `probe/captures_before/` (the original assessment), `probe/captures_before2/`
(HEAD0, the content and speed baseline), `probe/captures_after2/` (the fixed build), all committed at `4741b2a8`;
the inventories `inventory/<id>__<theme>.tsv` and `inventory/perf.tsv` of both runs; `gate.md`; the coordinator's
control runs `captures_cueh0` / `captures_cuefx` / `captures_perfh1|perff1|perfh2|perff2` / `captures_plh0` as
evidence (not `plh0b` / `plfxb`). I read the maintainer's rules (`maintainer-rules-content-first.md`) in full and
applied them in their order: content first, then speed, then colours. I did not run the program or a probe. I did
not re-run `gate512.py` in place either, because it rewrites the committed `captures_after2/gate.md`. Instead I
re-implemented its checks, and more, in scratch scripts under `%TEMP%\c512_1B\`.

How I checked (787 pairs before2 -> after2, both themes):
- **Inventory**: every row of both inventories (top-level and child windows; class, id, visible, text **and rect**).
  The gate compares only visible children by class and id. I also compared top-level windows and rectangles.
- **Pixels**: a per-pair diff and a 16x16-block edge-loss map, which flags blocks where the edges fell below 40 % of
  before. I also built "ink" maps: text pixels with luma >= 200 in Dark and <= 110 in Default. Every flagged block was
  looked at in contact sheets and zooms. I also reviewed full-size pairs of the Configuration pages, every core
  dialog, the plug-in dialogs and configurations, the viewer windows and their menus, and the native plug-in menus.
- **Label ends**: for checkbox rows, dialog checkbox labels and list-view rows I measured the x of the first and the
  last ink column, in Dark and Default.
- **Colours**: sampled with PIL (`#RRGGBB` counts in control rectangles from the inventories); contrast = WCAG 2.

---

## Content

Inventory result: **no visible child window is missing, hidden, re-texted or moved** in any of the 787 pairs. Rect
differences: 0. Every top-level difference is benign:
- 87 converted Dark menus gain a `SysShadow` window (the drop shadow of the now program-drawn popups).
- `core-menu-files-new-parent` / `-viewwith(-parent)` Dark count `PopupMenuClass` windows differently by the moment
  the inventory was written. The images are the same size and show the same items.

The pixel and visual review found the following content losses. Each one is either proven to be a capture artefact
by the rule-3 standard, or listed as a loss.

### C-1 (LOSS, severity 9) Dark list views with check boxes: item text and icons moved 3 px right; truncated labels lose characters
- Where: every `LVS_EX_CHECKBOXES` list view in Dark. Measured in `core-list-import-groups`, `core-dlg-import-groups`,
  `core-config-hot-paths` / `core-dlg-hotpaths`, `core-config-views` (Available Columns), `core-list-autoconfig` /
  `core-dlg-autoconfig` and `core-list-find-ignore(-toggled)` / `core-dlg-find-ignore`. `core-config-icon-overlays`
  uses the same path.
- What: the state-image cell of the Dark checkbox image list is 3 px wider than the native one.
  - Ink segments of the row "User menu" in `core-list-import-groups__dark`: HEAD0 (`before`, `before2`) glyph at x
    11-21, text from x **28**; after2 glyph at x 11-23, text from x **31**. Default before2 / after2 both start at 28.
  - Text ends move by the same amount: Hot Paths "Downloads" ends at 90 -> 93; autoconfig row 169 -> 172; Views
    column 103 -> 106.
  - Where a column already ellipsizes, a character more is lost. Import groups: "FTP connections (bookmarks, proxy
    servers, server **typ…**" (HEAD0 Dark and Default) becomes "...server **ty…**" (after2 Dark).
- Why it is a loss: rule 1 ("whole, not cut"). It is the same class as the round-1 regression "... at one" -> "... at
  on", which the run itself treated as severity 9.
- Not caught by the gates: the edge density is unchanged, the inventory has no per-item text, and the list's rect is
  unchanged.
- Proposal: make the Dark state image list exactly the size the native list uses (the same `cx` / `cy` as
  `ListView_GetImageList(LVSIL_STATE)` of the native list, or `GetSystemMetrics(SM_CXSMICON)` / DPI as HEAD0). Draw
  the 13-px glyph centred in that cell (palette 1.3: "centred in the 16-px (scaled) cell"). Then re-measure the
  first text column of every list above against HEAD0.

### C-2 (LOSS, not proven to be an artefact - severity 9 by the rules) `core-dlg-autoconfig` Default: the status bar is partly painted
- Where: `core-dlg-autoconfig__default.png` (after2), the bottom strip y 292-315, rect of `msctls_statusbar32` 1019.
- What: the status bar's top separator line is drawn only from x 8 to about x 250, and the size grip is missing. Both
  are whole in `before`, `before2` and `after1` Default, and in after2 Dark.
- Rule-3 evidence available:
  - The inventory is identical (the status bar is visible with the same rect).
  - The core's status bar code is not in the diff `a3e853aa..HEAD`, and in Default the new paths should be inert.
  - Missing: a second capture method of this capture. The index has no window-DC note, so the probe's two methods
    agreed within its 1 % threshold, which is larger than this strip. Also missing: a HEAD0 run of this dialog under
    the same conditions. The control runs `cueh0` / `cuefx` do not contain it.
- By the binding rule this is a defect until proven otherwise. Clearing it is cheap: capture this dialog in Default
  on HEAD0 and on the fixed build back to back, with the window DC forced, and compare the strip.

### Proven capture artefacts (each checked against all three legs of rule 3)

| Capture | What is missing | Second method | Inventory | HEAD0 same conditions | Verdict |
|---|---|---|---|---|---|
| `core-config-viewers` Default | OK, Cancel, Help | `cuefx` (fixed build, same page, Default): PrintWindow differed in 4724 sampled px, the window DC (whole strip) used | identical, buttons visible, same rects | `before2` same page: PrintWindow differed in 1249 px (= the strip) and the window DC was used; `cueh0` 1753 px, the same | artefact (stale PrintWindow frame) |
| `core-config-confirmations` Default | Cancel, Help (OK present) | `cuefx`: 4705 px, window DC whole | identical | `before2` same page: 67433 px stale PrintWindow | artefact |
| `codeview-menu-view(-selected-*)`, `codeview-menu-view-sub-color-scheme`, `mdview-menu-view(-selected-*)`, `mdview-menu-view-sub-color-scheme` Default (BLANK 2 of 4 + 6 below the gate's 70 %) | the bottom rows | `-surface` and `-wmprint` of the same popups are **pixel-identical to before2** (diff 0.0) | identical | HEAD0 gives the same partial first capture with the same edge count: `before` / `plh0` = after2 (e.g. 2916 = 2916, 3364 = 3364, 3925 = 3925 in my edge measure) | artefact (native popup caught mid-paint) |
| `gitclient-menu-repository`, `gitclient-menu-view`, `gitclient-menu-file(-selected-*)`, `peviewer-menu-view` Default | the bottom rows (BLANK 2 of 4; `-file` / `peviewer` lose 1 row, below the gate) | `-surface` and `-wmprint` pixel-identical to before2 | identical | no HEAD0 run of these popups shows the partial capture; the mechanism is shown on HEAD0 on the Code View / MD View popups of the same kind | accepted as an artefact: the second method of the same popup at the same moment proves the content is drawn. The HEAD0 leg is by analogy |

Other differences reviewed and not content: keyboard-cue underlines and focus rectangles, in Dark too. `perff1` of
the fixed build shows none on the same page, so they follow the session state, not the build. Also: the caret, the
clipboard (Paste enabled), shell context-menu items, live data (free space, times), the viewer caption activation,
and Renamer's preview rows, which are empty in `before2` and filled in after2 (a gain).

---

## Speed

`gate.md` PERF lists 88 windows over +10 % and +1 ms. I matched each one with every control run that contains it.
`perfh1` / `perfh2` are HEAD0 and `perff1` / `perff2` the fixed build, alternating: Dark, config + menus + dialogs,
80 windows. `cueh0` / `cuefx`: Default config, 57 windows. `plh0`: 5 windows, none of them flagged.

Distribution of after2 / before2 per group (median, p10-p90):
- core Dark 1.20 (0.94-1.48)
- core Default 1.02 (0.92-1.11)
- plug-in Dark 0.88 (0.78-1.15)
- plug-in Default 1.26 (1.12-1.47)

So the two runs were under different load per pass. That is why a control run under the same conditions is needed
for each flagged window.

**Settled by the alternating control runs (52 windows):** fixed / HEAD0 is at most 1.07, or the difference is under
1 ms. Examples:
- `core-config-general` Dark 0.66, `core-dlg-changeattr` Dark 0.90 (after2 +82 %), `core-dlg-pluginsmgr` 0.93.
- `core-menu-plugins-lastplugin` 0.83 (after2 +122 %).
- `core-dlg-changedir` 1.15 but +0.53 ms.
- Default `core-config-general` 1.02.

I verified the coordinator's table (fix-log *PERF gate of after2*) on these numbers.

### S-1 (severity 9, blocks) The PERF gate is not settled for 36 windows; one of them is 8x slower in Dark
Not settled because they **contradict** the control or the control is **not comparable**:

| window | theme | before2 ms | after2 ms | control |
|---|---|---|---|---|
| `core-config-panels-combo-focused` | dark | 12.91 | 18.51 | above the gate in **both** alternating pairs: 17.92 / 16.15 = 1.11 (+1.8 ms), 13.69 / 12.24 = 1.12 (+1.5 ms). The same page at rest is 1.06 / 1.07. The focused combo's L2 outline path is the one difference |
| `core-ctx-panel-item` | dark | 6.29 | 7.87 | not comparable: `perfh1/perff1/perff2` captured a different shell menu (a folder, 26 rows, vs a file, 21 rows), and `perfh2` 0.09 ms is a closing popup. The fix-log calls it settled; it is not |

**No control run at all (34)**. The fix-log's proof run did not include plug-ins, the main window, states, the
viewer or live captures:

| window | theme | before2 ms | after2 ms | Δ |
|---|---|---|---|---|
| **`ftp-config-0-general`** | **dark** | **7.75** | **61.93** | **+699 %** (2 samples; the other 7 FTP pages in Dark are not slower) |
| `core-main-cmdline-focused` | dark | 15.64 | 25.24 | +61 % |
| `core-main-window` | dark | 20.83 | 26.28 | +26 % |
| `core-dlg-find-ignore` | dark | 4.96 | 6.06 | +22 % |
| `core-live-config-to-dark` | dark | 13.84 | 15.42 | +11 % |
| `core-menu-files-viewwith` | dark | 6.35 | 7.44 | +17 % |
| `core-state-checkbox-indeterminate` | dark | 10.26 | 11.51 | +12 % |
| `core-state-combo-droplist-rest` | dark | 12.43 | 14.12 | +14 % |
| `core-state-listbox-selected-focused` | dark | 17.56 | 19.37 | +10 % |
| `gitclient-config-2-page2` | dark | 8.68 | 9.98 | +15 % |
| `gitclient-config-3-page3` | dark | 8.02 | 9.29 | +16 % |
| `core-viewer-window` | default | 3.12 | 4.19 | +34 % |
| `filecomp-window-surface` | default | 4.48 | 9.18 | +105 % |
| `filecomp-config-0-general` / `-1-colors` / `-2-default-compare-options` | default | 9.41 / 11.08 / 11.88 | 11.84 / 14.33 / 15.30 | +26 / +29 / +29 % |
| `ftp-config-0-general` / `-1-defaults` / `-2-confirmations` / `-3-operations-1` / `-4-operations-2` / `-5-advanced` / `-6-logs` | default | 5.85 / 11.85 / 6.23 / 12.95 / 9.03 / 9.85 / 5.95 | 6.90 / 19.08 / 7.26 / 17.34 / 11.77 / 11.44 / 7.42 | +18 / +61 / +17 / +34 / +30 / +16 / +25 % |
| `gitclient-config-0-page0` / `-2-page2` / `-3-page3` / `-4-page4` / `-5-page5` / `-6-page6` | default | 9.99 / 8.00 / 6.97 / 10.08 / 11.30 / 7.39 | 12.57 / 10.44 / 9.29 / 14.66 / 14.61 / 9.60 | +26 / +30 / +33 / +45 / +29 / +30 % |
| `gitclient-window-surface` | default | 12.55 | 14.25 | +14 % |
| `pictview-config-0-appearance` / `-1-colors` / `-3-tools` / `-4-advanced` | default | 6.40 / 5.70 / 6.81 / 6.93 | 8.02 / 7.52 / 8.43 / 8.36 | +25 / +32 / +24 / +21 % |

- Most of the 34 are within the drift of their pass (core Dark x1.20, plug-in Default x1.26). That is plausible, but
  it is not a measurement under the same conditions (rule 3, performance rule 1).
- `addressed_2.md` says "Default plug-in windows +15..+30 %". `ftp-config-1-defaults` +61 % and
  `filecomp-window-surface` +105 % are outside that range.
- `ftp-config-0-general` Dark (x8) is far outside any drift and has no explanation anywhere in the fix-log.
- Default must be unchanged; the Default plug-in pages are unproven.
- Proposal: run the alternating HEAD0 / fixed / HEAD0 / fixed control for the plug-ins (both themes), the main
  window, the states and the viewer, with at least 10 repaints per window. Re-measure `ftp-config-0-general` Dark in
  particular, and `core-config-panels-combo-focused` with more samples. If FTP page 0 stays slow in Dark, find the
  cost: it is the first page of a sheet with a dark tab strip.

The remap costs in fix-log *Cost of the per-pixel remaps* come from `probe/remapbench/`. I could not re-run them
(no execution), so they are not verified by me.

---

## Findings

### Package I1

**F-01 DONE.** Sampled the 23-px right band of each popup (`-surface`, Dark, before -> after2):
- Code View *View*: #000000 16 px -> 0; #F0F0F0 32 -> 48 px (the arrows in the row ink, 12.08:1).
- MD View: the same.
- Git Client *Actions*: the disabled-row arrows are #969696 (4.66:1).
- Selected rows: #FFFFFF.

**F-02 DONE.** Code View and MD View rows that are light across more than 50 % of the width: before, y 50 #F0F0F0
(984 px); after2, none at y 50 in both the PrintWindow and the window-DC capture. (The client area below stays
white #FFFFFF / #F2F3F5 in both runs; that is the WebView content, not this finding.)

**F-03 DONE** (with a severity-1 note, see N-3).
- Internal viewer, PE Viewer, File Comparator, Disk Map:
  - menu bar #FFFFFF -> #2D2D2D;
  - popups #F9F9F9 -> #2D2D2D;
  - selected row #264F78;
  - separators #1A1A1A / #464646;
  - check, radio and arrow glyphs in the row ink.
- Every item, shortcut, check mark, radio dot and submenu arrow is present: compared item by item for all 7
  internal-viewer popups and the 4 File Comparator / Disk Map popups. The *Convert* popup has all 37 items, 1 column.
- The row under the bar: window DC 0 light rows in all four windows.

**F-04 DONE.** Separator rows #3A3A3A (30 / 45 / 60 px per popup) -> #1A1A1A + #464646 pairs in Code View, MD View,
Git Client and the new shared menus.

**F-05 DONE.** `gitclient-window` x 553-569, y 150-167: #264F78 78 px + #FFFFFF -> #383838 51, #969696 18, #F0F0F0
19.

**F-06 inbox confirmed** (the native `#32768` frame, not reachable without a thread hook).

### Package I2

**F-07 DONE.** `core-config-confirmations` Dark: the black strip is gone; every row shows its glyph and the checked /
unchecked states match Default. `core-list-find-ignore`: #000000 416 px -> 0, glyph #969696 / #F0F0F0 on #383838.

**F-08 DONE.** `IDL_CHD_DRIVES` (252,136,668,156):
- before: chip #F0F0F0 4368 px with letters #F0F0F0 (1.00:1);
- after2: chip #2D2D2D 3193 px on the strip #383838 (chip/strip 1.17:1, as the palette mirrors Default), letters
  #F0F0F0 12.08:1;
- separators strip: letters #969696 on #383838 (3.96:1).

**F-09 DONE.** Checked box `core-config-general-checkbox-checked`: #60CDFF 153 px -> 0; fill #383838, border
#969696, mark #F0F0F0 / #FFFFFF.
- Indeterminate: #60CDFF 142 -> 0, bar #F0F0F0.
- Scan of all 304 after2 Dark captures for #60CDFF: the only accent left is the Configuration tree's 444-px focus
  frame (F-22, inbox).
- No plug-in dialog has accent checkboxes.
- Labels unchanged: the label ink starts and ends at the same x as HEAD0 on General, FTP and others (the round-1
  regression is fixed).

**F-10 RETURN (severity 2).** Only the neutral pixels of a disabled checkbox label are remapped (#CCCCCC -> #969696).
The ClearType fringe pixels keep their light values.
- Measured: *Execute through shell* (`core-config-user-menu`, 256,657,368,677): 195 of 566 ink pixels are brighter
  than #969696, the brightest #CCCCB4 (8.44:1 on the face). FTP *Save password* (disabled): 119 of 370, the same
  colours (#B4B482, #CCB482, #9CCCCC ...).
- Before, 257 / 164 of those pixels were bright. So the label is dimmer, but it is a fringed mix of #969696 and up
  to #CCCCB4 instead of "#969696 flat" (palette 1.1). The disabled radio labels next to it are flat.
- Readable, cosmetic.
- Proposal: map every label pixel by its brightness relative to the face, chromatic ones too (the 511 hot-key remap
  does that), so the brightest pixel is #969696.

**F-11 RETURN (severity 9, = C-1).** The dark glyphs are right: Views / Hot Paths / import groups #F3F3F3 + #005FB8
-> #383838 / #969696 / #F0F0F0. But the image-list cell is 3 px wider and moves and cuts the row text (see C-1).

**F-12 DONE.**
- Edit rest: #9B9B9B -> #555555 (1.85:1 on the face).
- Edit focused: #FFFFFF -> #969696 (2.52:1 to rest).
- Drop-list rest: #9B9B9B -> #555555. Focused: #969696 outline (the dotted focus rectangle inside is the native
  cue).
- Also checked: SFTP configuration (focused #969696, rest #555555), Code View configuration *Font* #FFFFFF ->
  #969696, PictView *Zoom To* focused #969696.

**F-13 DONE.** Configuration tree: outer #828790 -> #555555, inner #383838. Drive strips: outer #555555. Git Client
password list and PE Viewer list boxes: L1.

**F-14 DONE.** `core-state-spin-rest`: #FAFAFA / #F0F0F0 / #ABADB3 -> #383838 348 px, outline #555555, arrows #F0F0F0
(10.29:1). The date-picker spins are dark as well. Hot state NOT DRIVEN (owed to a person).

**F-15 DONE.** `core-dlg-changeattr` Modified date (110,145,190,161):
- before: #A1A1A1 / #838383 with #FFE8B9 / #B9E8FF fringes;
- after2: one grey #969696 without chromatic pixels (the unchecked picker's date is grey in Default too:
  #6D6D6D on white);
- picker border #8A8A8A -> #555555; the disabled time picker #464646 border on #2D2D2D.

**F-16 DONE.** Recycle Bin group box: #3A3A3A / #101010 -> #555555. FTP *Connect* separator (386,107): #101010 +
#3A3A3A -> one #555555 row.

**F-17 DONE.** `core-state-combo-disabled`: face #333333 -> #2D2D2D, border #404040 -> #464646, text #646452 /
#6D6D6D -> #969696 (4.66:1). Find Advanced *KB* / *day*: the same.

**F-18 DONE.**
- Default button ring #FFFFFF / #E5E5E5 -> #969696 / #898989.
- Rest #9B9B9B / #8B8B8B -> #555555 / #4F4F4F.
- Focused non-default #969696.
- Disabled #464646 (Git Client *Edit... Delete*, PE Viewer *Add ->*).

**F-19 DONE.** Appearance *Font ▸* (249,220,327,243): the bevel #464646 / #3A3A3A / #1A1A1A / #555555 -> flat #555555
198 px.

**F-20 DONE by code.** At 96 DPI the tab strips are pixel-identical to before2 (FTP, File Comparator; PictView and
FTP *Advanced* differ only below the strip). 150 % is NOT DRIVEN and owed to a person.

**F-21 limit confirmed** (#0078D7 text selection in the edits, list-box selection in PE Viewer / FTP).

**F-22 inbox confirmed** (tree #60CDFF focus frame; list views #2D4960 / #0078D4).

**F-23 inbox confirmed.**

**F-24 artefact confirmed:** `core-live-config-to-dark` after2 = before2 (diff 0.0002); not reachable by a user.
See N-1 for the reachable live switch.

### Package I3

**F-25 DONE.** DB Viewer header *Id* and the current cell: #B6BED2 -> #264F78, text white ClearType (≈8.3:1), focus
frame #969696.

**F-26 DONE.** Vertical track #F0F0F0 -> #171717, horizontal #F0F0F0 / #E3E3E3 / #FFFFFF -> #171717 / #464646, rebar
separator #A0A0A0 / #696969 / #F0F0F0 -> #1A1A1A.

**F-27 DONE.** Disk Map path bar #99B4D1 -> #264F78, edges #F0F0F0 / #FFFFFF / #A0A0A0 -> #2D2D2D / #464646 /
#1A1A1A, text light.

**F-28 DONE.** Registry search status bar #F0F0F0 -> #2D2D2D face, text #F0F0F0 (12.08:1).

**F-29 DONE.** DB Viewer binoculars #000400 (29 px) -> #DADADA.

**F-30 DONE.** Undelete list scrollbar #F0F0F0 / #FFFFFF -> #171717.

**F-31 DONE.** Renamer *New Name* #6D6D6D (2.27:1) -> #969696 (3.96:1). Also *Original Name* #000000 -> #F0F0F0
(`before` had black text there).

**F-32 artefact confirmed** by two methods and HEAD0. At y 300 the right pane's left edge is #A0A0A0 in PrintWindow
but #1A1A1A in the window DC, in `before`, `before2` and after2 alike; the bottom edge is #FFFFFF in PrintWindow and
#464646 in the window DC.

**F-33 inbox confirmed.**

**F-34 artefact confirmed:** `pictview-menu-1` / `-3` and `dbviewer-menu-1` are complete in after2 Dark (*Recent
Directories* arrow, separator, *Exit*).

**F-35 next item confirmed** (pages 1-2 not judged).

---

## Default

- 288 of 394 Default pairs are pixel-identical to before2. Every one of the 106 others was classified from the diff
  bounding boxes and side-by-side images:
  - keyboard-cue underlines and focus rectangles (follow the session; `cueh0` HEAD0 shows them too);
  - the caret and the viewer caption activation;
  - Paste enabled (clipboard) and live free space;
  - partial native popups (the artefacts in the table above);
  - `codeview-menu-view-sub-encoding`: before2 was partial, after2 is whole.
- None of these is a drawing change in Default. Fields, buttons, checkboxes, list frames, menus, DB Viewer, Undelete
  and Checksum are identical where no cue is shown.
- Open in Default: **C-2** (Autoconfiguration status bar, not proven) and the unproven Default plug-in paint times
  in **S-1**.

---

## New defects

### N-1 The live switch with non-modal windows open is not in the after material (severity 6, blocks)
- Where: `captures_after2/index_plugins.tsv` `live-section default`: "NOT DRIVEN: the section failed: the program did
  not show its main window" (`result_after2_plugins.txt` lines 756-760). `before2` failed the same way. Only
  `before` (HEAD0) has the 38 `*-live-*` captures: internal viewer, Code View, MD View, PictView, File Comparator,
  Git Client, Find, with their menus after Default -> Dark -> Default.
- Why it matters:
  - Rule 1 asks for content "before and after a live theme switch".
  - G1 asks that "a live switch back must leave nothing changed (menus released)".
  - The new code that converts and releases menus on a switch (`themes_darkmenu.h`, Disk Map
    `WM_APP_THEMECHANGED`) has no capture at all.
  - The gate reports 0 because the section is NOT DRIVEN on both sides.
- Proposal: fix the probe's live section (the main window does not appear) and capture it on HEAD0 and the fixed
  build; compare the content of every window and menu after each switch.

### N-2 The probe's cross-check and the gates cannot see a missing OK / Cancel / Help strip (severity 4, blocks)
- Where:
  - `core-config-viewers__default` (after2) has no OK / Cancel / Help;
  - `core-config-confirmations__default` has only OK;
  - `core-dlg-autoconfig__default` has a partly painted status bar.
- None of them is in `gate.md`: BLANK edge ratios are 0.95-0.99, INVENTORY compares only class, id and visibility.
  The probe kept the PrintWindow frame because it differed from the window DC in less than 1 % of the sampled pixels.
  The whole button strip is about 1.0 % (before2 on the same page: "1249 of 122108"). So a stale frame that lacks
  exactly the buttons passes the cross-check.
- I could prove two of the three are artefacts only with control runs that happen to contain those pages.
- Proposal:
  - Lower the cross-check threshold (or always take the window DC for Configuration and dialogs).
  - Add a per-control ink check to the gate: every visible child's rect from the inventory must contain about as much
    ink as before.
  - Add a per-row ink-start check for list views; C-1 would have been caught.

### N-3 The internal viewer still renders the light row under its menu bar when asked to print itself (severity 1, Inbox)
- Where: `core-viewer-window__dark` and `peviewer-window__dark` (PrintWindow): y 50, #F0F0F0 across 984 px. The
  window DC (`-surface`) is clean.
- Code View, MD View, File Comparator and Disk Map are clean in **both** methods. So the shared header's row repaint
  lacks the `WM_PRINT` path that the others have.
- Not visible on screen at the capture moment.

### N-4 A disabled time picker's spin keeps the enabled look (severity 1, Inbox)
- Where: `core-dlg-changeattr` and `core-dlg-find-advanced` Dark: the time picker (202,143,277,163) is disabled
  (fill #2D2D2D, border #464646). Its spin keeps the input fill #383838 (163 px) and the rest outline #555555, with
  #969696 arrows.
- That is a lighter block inside a disabled field.
- Proposal: in a disabled spin, fill with the face and use the disabled border #464646 (palette 1.5 *disabled*).

---

Summary:
- **Content losses:** C-1, a real regression. Dark checkbox list views shift text 3 px and an ellipsized label loses
  a character. C-2 is not proven: the Autoconfiguration status bar in Default. Two Default Configuration captures
  without buttons and 8 partial native menus were proven artefacts.
- **Speed:** S-1. 36 PERF rows are not settled. `ftp-config-0-general` Dark went from 7.75 to 61.93 ms with no
  control run. `core-config-panels-combo-focused` is over the gate in both alternating pairs. The other 52 rows are
  settled by the control runs.
- **Colours:**
  - DONE 24: F-01 to F-05, F-07 to F-09, F-12 to F-20, F-25 to F-31.
  - Status confirmed 9: F-06, F-21, F-22, F-23, F-24, F-32, F-33, F-34, F-35.
  - RETURN 2: F-10 severity 2, F-11 severity 9 (= C-1).
- **Default:** unchanged apart from C-2 and the unproven plug-in timings.
- **New defects:** N-1 severity 6 (live switch not captured), N-2 severity 4 (probe and gate blind spot), N-3 and
  N-4 severity 1.
- **Blocking (4+):** C-1 / F-11, C-2, S-1, N-1, N-2.

ITERATION RETURN (5 findings of severity 4+)
