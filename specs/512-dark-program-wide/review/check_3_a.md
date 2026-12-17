# Checker report check_3_a - feature 512, iteration 3, checker A

Material judged (commit `dacd8c1e`):
- `probe/captures_before/`: the original assessment, HEAD0.
- `probe/captures_before2/`, `captures_before3/`: HEAD0 with the improved probes; the content and speed baseline.
- `probe/captures_after7/`: the fixed build of 20:43 (523ff280 code), with `gate.md`, inventories, `perf.tsv` and the
  logs `result_after7_core.txt` / `result_after7_plugins.txt`. `captures_after5/` and `after6/` were used only to
  locate what changed between runs.
- The control runs in the probe folder: `p6h1 p6f1 p6h2 p6f2`, `p5*`, `st5*`, `stf1 sth1 stf2 sth2` (STRIP rows),
  `result_diag_dg[hf][12].txt`, and every other Default and Dark run with Configuration pages (for the strip count).

Rules applied word for word: `review/maintainer-rules-content-first.md`, in its order: function first, then speed,
then colours. I did not run the program or any probe. I did not re-run `gate512.py` in place; I imported its
functions read-only. I wrote nothing in the repository except this file. I did not read the other checker's report.
Scratch work is in `%TEMP%\c512_3A\`.

How I checked (my own scripts; stricter than `gate512.py`):
- **Inventory.** Every row of both inventories, child **and** top-level windows, compared on class, id, visible, text
  and rect: 820 pairs before3 -> after7 and 787 pairs before2 -> after7.
- **Per-control edges and ink.** For every visible child of the captured window, present in both inventories with the
  same rect:
  - the edge pixels of its crop (flag under 75 % of before; the gate uses 50 %);
  - its text-like pixels inside a 3-px inset (Dark luminance >= 120, so #969696 counts; Default <= 90): count, first
    and last ink column (flag a 15 % loss or a label end moved by more than 1 px).
  - Every flagged control was looked at, before3 and before2 (before2 has the keyboard cues off, before3 on).
- **Pixel diffs.** Per-id diffs before3 -> after7, before2 -> after7, after5 -> after7 and after6 -> after7, with the
  bounding box of every difference over 3 units. Every differing Default capture was viewed side by side.
- **Accent scan.** #60CDFF, #0078D7, #0078D4, #005FB8 counted in every Dark capture, before3 vs after7.
- **Colours** sampled with PIL; contrast is WCAG 2.

---

## Content

**No content loss found, in either theme.**

### Inventory
- Child windows: **identical in all 820 pairs** before3 -> after7 (class, id, visible, text, rect). Against before2 the
  only difference is the About box's "checked 16. / 17. prosince 2026" (a date).
- Top-level differences, all benign:
  - a `SysShadow` window beside the owner-drawn Dark popups of the internal viewer / PE Viewer, File Comparator and
    Disk Map (89 captures);
  - `core-menu-files-new(-parent)` Default: the shell-filled *New* submenu is open in after7 (one more
    `PopupMenuClass`), so after7 holds more.
- Size changes: only the converted Dark popups (narrower, e.g. `core-viewer-menu-convert` 326x839 -> 250x846) and
  `core-ctx-panel-empty` (237 -> 181 px wide in **both** themes against before3, equal to before2: a shell menu).
  I compared the converted popups item by item (`core-viewer-menu-convert`, `-view`, `diskmap-menu-options`):
  every item, shortcut, check, radio and arrow is present. They are pixel-identical to after5.

### Per-control check, Dark (before3 and before2 -> after7)
Every flag is a colour change asked for by a finding, or the keyboard-cue state:
- borders and frames that were white / #9B9B9B / #828790 and are now L1 #555555 (fields, list boxes, the tree,
  push buttons, the size-grip corner next to *Help*);
- accent checkbox glyphs replaced by the monochrome glyph (#383838 / #969696 / #F0F0F0);
- light spins, scrollbars, drive chips, the DB Viewer grid, the Disk Map path bar and the Registry search status bar
  now dark;
- 2-px shorter "label ends" of the first checkbox of 7-Zip, Checksum, File Comparator, MD View, PictView, UnCAB,
  UnISO, Find Advanced: the dotted focus rectangle of before3 (cues on). Against before2 (cues off) none of them is
  flagged.

Looked at side by side, with zooms: `ftp-dlg-connect`, `sftp-dlg-connect`, `undelete-dlg-restore`, `renamer-dlg`,
`checksum-dlg-verify`, `core-dlg-import-source`, `peviewer-config`, `core-config-appearance`, `ftp-config-3/4`,
`gitclient-config-2`, `dbviewer-window`, `filecomp-live-1-dark`, `pictview-menu-1`. All whole:
- *Allow only one instance of Tandem Commander at one time* ends where HEAD0's does (pre-existing cut, Inbox).
- `renamer-dlg` Dark: all three preview rows have size, date, time and path (after5 lacked the third row's, before2
  had an empty list).
- `undelete-dlg-restore` Dark: all 7 disk rows and every column; the horizontal scrollbar is now dark.
- `peviewer-config` Dark (the gate's one CONTROL row): an empty list whose before3 image carries a white frame and
  the cue focus rectangle; all 13 sections of the second list are present.

### Default (before2 -> after7 per control: 0 flags)
84 Default captures differ from before3, 51 from before2. Classified one by one:
- keyboard-cue underlines / focus rectangles (before3 had cues on): Configuration pages, Plugins Manager, About,
  Change Attributes, Compare Directories, PictView Zoom;
- data: clocks in the time pickers, file times (main window, panels, Renamer, Disk Map, Git Client), free space
  (*Change Drive* menu, Undelete);
- the window-DC retakes of `core-config-tabs` / `-viewers` (see *New defects* N3A-1: the client is pixel-identical
  to before2, the caption is missing from the capture);
- `-surface` captures of the viewer windows: the desktop around the window differs; the window itself is identical;
- PrintWindow-only partial native popups (`peviewer-menu-convert`, `gitclient-menu-actions`, `mdview-menu-view*`):
  their `-surface` and `-wmprint` siblings are **pixel-identical** to before2 and before3. The same mechanism on HEAD0:
  `codeview-menu-view-sub-encoding` Default is blank in before2, before3 and after6 and whole in after7;
- HEAD0's own partial captures (`core-config-history` / `-language` / `-tree-view` strips in before2,
  `core-menu-files` without *Exit*): after7 holds more.

### The OK / Cancel / Help strips (C-1) across every run
Configuration pages (701x750) whose strip has under 300 edges in the capture:

| build | Default runs | pages with an unpainted strip | per run |
|---|---|---|---|
| HEAD0 | before, before2, before3, cfh0, cueh0, sth1, sth2 | 3, 3, 0, 0, 2, 1, 1 = 10 | 1.43 |
| fixed | after1, after2, after3, after5, after6, after7 (first capture), cffx, cuefx, stf1, stf2 | 3, 1, 2, 1, 1, 3, 0, 2, 1, 0 = 14 | 1.40 |

Dark: 0 in every run of both builds since after2 (HEAD0 `before` had 2). The STRIP rows are measured on both builds
(`sth1`, `sth2` run on `%TEMP%\tc512_before_build`) with the identical signature: capture 0 / 0 / 0 edges, window DC
202 / 296 / 248 a moment later, nothing pending, the same after a repaint of the button alone. Two methods, the
inventory and HEAD0 under the same conditions: rule 3 is met. after7: every Configuration capture has its strip
(STRIP-SUMMARY 0 / 30 in both themes; Tabs and Viewers retaken from the window DC; Command Shell's note "1 push button
unpainted" is the disabled 20x20 browse button, the capture is pixel-identical to before2).

Observation (not a finding): the page that loses the strip in the fixed build's **full** runs was Viewers in 4 of 6
(after2, after3, after5, after7), never in HEAD0's 3 full runs. The overall rate is equal and the Default code path
is unchanged, so I do not count it; if the next fixed full run loses Viewers again, it is worth one look.

---

## Speed

**No speed regression found.**

Alternating runs of one session, recomputed:
- `perfcmp512.py p6h1,p6h2 p6f1,p6f2 dark` (config, menus, dialogs, states; 90 windows): median mean ratio
  **1.006**, best-of 1.006; pairs 1.019 / 1.005; same build 1.001. **No window** with best-of over +10 % and 1 ms.
  Sum of the 34 Dark Configuration pages: HEAD0 369.6 / 374.4 ms, fixed 360.6 / 362.6 ms.
- `diagcmp512.py dgh1,dgh2 dgf1,dgf2`: Change Attributes 10.62 / 10.57 -> 11.23 / 11.00 ms (**1.049**, +0.5 ms);
  Plugins Manager 12.81 / 12.95 -> 13.49 / 13.37 ms (**1.043**, +0.55 ms). Both inside the gate.
- `perfcmp512.py st5h1,st5h2 st5f1,st5f2 default`: 0.873 (same build 0.828: noisy, no regression direction).

The gate's PERF list (39 rows, single pass) is load, measured:
- the 34 Dark Configuration pages sum to 525.1 ms in after7 and 462.7 ms in after6, against 360-375 ms in every quiet
  run of either build; HEAD0's own loaded runs reach 445.0 (before3) and 442.4 (perfh3);
- the pages doubled in after7 (General 25.80, Views 32.02, User Menu 23.79) are 11.5 / 14.1 / 11.8 ms in p6f1/p6f2,
  equal to p6h1/p6h2;
- after5, a full run of the same checkbox code, sums to 360.6 ms, so a full run as such is not slower.

Across all single passes (HEAD0 before2, before3 vs fixed after5, after6, after7), per-window best-of:
- core Dark 0.991 (110 windows), plug-ins Dark 0.928, plug-ins Default 0.971: no window over the threshold;
- core Default 0.984; two rows over best-of, both inside HEAD0's spread in other runs:
  - `core-menu-edit-advanced`: HEAD0 4.52 / 3.03 / 7.57 / 5.07 / 5.85, fixed 4.54 / 4.77 / 4.65;
  - `core-state-checkbox-disabled-checked`: HEAD0 15.02 / 12.70 / 15.01 / 14.77, fixed 14.56 / 14.52 / 14.05 /
    14.64 / 12.43.

The largest single costs, from the dg diag (non-blocking, see N3A-3): the disabled checkbox of Plugins Manager
0.23 -> 0.46 ms, the disabled time pickers of Change Attributes up to +0.3 ms (511 remap).

Default timing is unchanged.

---

## Findings F-01 .. F-35

369 of 403 Dark captures are pixel-identical between after5 and after7; the other 34 differ by data, captions, cue
state, the password mask, Renamer's preview and the File Comparator live capture. I sampled each site in after7
myself (not carried over).

### Package I1
- **F-01 DONE.** MENU-ARROW rows of after7 for Code View, MD View, Git Client, PictView, DB Viewer, Disk Map, the
  internal viewer and PE Viewer, in all three capture methods: arrow #F0F0F0 on #2D2D2D 12.08:1; selected #FFFFFF on
  #264F78 8.50:1.
- **F-02 DONE.** VIEW-LINE-codeview / -mdview: y50 #2D2D2D x984, 0 light pixels, PrintWindow and window DC (HEAD0
  #F0F0F0 x984).
- **F-03 DONE.** `core-viewer-window` menu bar y30-50: #2D2D2D 6311 px, text #F0F0F0 (before3 #FFFFFF 5919 px).
  Popups #2D2D2D / #264F78 with every item. The 17-px segment of iteration 2 is gone: window DC y50 has **0** light
  pixels across x 8-991 in `core-viewer-window-surface__dark` and `peviewer-window-surface__dark` (after5: 17 px at x
  975-991). Remaining: PrintWindow only, see N3A-2.
- **F-04 DONE.** Viewer popups: separator #1A1A1A over #464646 (identical to after5, re-viewed).
- **F-05 DONE.** `gitclient-window` toggle x 553-568, y 150-166: #383838 51 px, #969696 18, #F0F0F0 19; no #264F78
  (before3: #264F78 78 px, #FFFFFF).
- **F-06 inbox confirmed.** `codeview-menu-view-surface`: #A0A0A0 766 px, unchanged. The native frame is Windows'.

### Package I2
- **F-07 DONE.** `core-config-confirmations` glyph column (240-330 x 110-300): #000000 3008 px -> 0; #969696 559,
  #F0F0F0 419 on #383838; tree frame #828790 190 -> #555555 190.
- **F-08 DONE.** Change Drive strip (252-668 x 136-156): #F0F0F0 4368 / #FFFFFF 860 -> 0; on chips #2D2D2D 3193,
  off #383838, strip frame #555555 868.
- **F-09 DONE.** `core-config-general-checkbox-checked`: #60CDFF 153 -> 0; 13x13 box, border #969696 (4.66:1 on
  the face), inside #383838, check mark #F0F0F0 2 px (10.29:1). Indeterminate: bar #F0F0F0 7x2 centred. Disabled
  checked: inside #2D2D2D, border and mark #969696. Accent scan: no checkbox accent left in any Dark capture; the
  remaining #60CDFF is the Configuration tree's 444-px focus frame (F-22) and single ClearType pixels.
- **F-10 DONE.** Pixels brighter than #969696 in the disabled labels, before3 -> after7: *Submenu* 47 -> 0,
  *Separator* 63 -> 0, *Execute through shell* 107 -> 0, *Open shell window* 88 -> 0, *Close shell window* 85 -> 0,
  *Show item in User Menu bar* 120 -> 0, Packers *Support long names* 96 -> 0, Plugins Manager *Show FS item...*
  237 -> 0. Brightest pixel #969696 (4.66:1). FTP / SFTP *Save password* read #969696 (viewed).
- **F-11 DONE.** `core-config-hot-paths` glyph column: #005FB8 2225 px -> 0; #969696 791, #F0F0F0 267 on #383838.
  Icon and text columns equal to HEAD0 (no shift).
- **F-12 DONE.** FIELD rows: edit rest #555555 / focused #969696, combo rest #555555 / focused #969696, both methods.
  `ftp-config-3-operations-1` sampled: focused combo ring #969696, the others #555555 (before3 all #9B9B9B).
  ZOOM-COMBO-FOCUS #555555 -> #969696.
- **F-13 DONE.** Tree and list frames #828790 -> #555555 (`core-config-views` row 128: 461 -> 462 px of #555555);
  inner white line gone (`core-dlg-import-source`, `sftp-dlg-connect`, `peviewer-config`).
- **F-14 DONE.** `core-state-spin-rest`: #FAFAFA 133 / #ABADB3 54 -> buttons #383838 348, outline #555555 130, arrows
  #F0F0F0. Hot state NOT DRIVEN (SPIN-HOT row; owed to a person).
- **F-15 DONE.** `core-dlg-changeattr` pickers (202-277 x 143-215): #FFE8B9 fringes 90 -> 0, #F3F3F3 / #E5E5E5 spin
  blocks -> 0; disabled pickers: border #464646, text #969696.
- **F-16 DONE.** 26 GROUP rows of after7: #555555, 1.85:1. `core-config-recycle-bin-groupbox`: #3A3A3A 530 ->
  #555555 771.
- **F-17 DONE.** `core-state-combo-disabled`: face #333333 -> #2D2D2D, border #404040 -> #464646 878 px, text
  #969696 (ClearType fringes #868664, the known severity-1 note).
- **F-18 DONE.** `core-state-button-default`: #FFFFFF 98 / #E5E5E5 65 -> #969696 91 / #898989 65 (4.27:1 on
  #333333); focused non-default the same; rest buttons #555555 (Git Client, Undelete, Checksum viewed).
- **F-19 DONE.** Appearance *Font ▸* (249-327 x 220-243): the bevel #464646 / #1A1A1A / #3A3A3A -> a flat #555555
  outline 198 px.
- **F-20 DONE at 96 DPI.** SHEET rows of the four sheets; strips unchanged. 150 % owed to a person.
- **F-21 limit, F-22 inbox, F-23 inbox: confirmed.** #0078D7 text and list-box selection, Windows' list-view
  selection with the accent frame, the tree's #60CDFF frame and the Colors samples are unchanged.
- **F-24 artefact confirmed.** `core-live-config-to-dark__dark` identical to after5 and before3.

### Package I3
- **F-25 DONE.** `dbviewer-window` cell / header (8-40 x 54-80): #B6BED2 274 px -> #264F78 290 px; text #FFFFFF
  8.50:1, frame #969696.
- **F-26 DONE.** Vertical scrollbar #F0F0F0 9398 -> track #171717 9175; bottom bar #EFEFEF -> #171717; the light band
  separator (x 276-281, 22 light rows) gone.
- **F-27 DONE.** Disk Map path bar: #99B4D1 13075 -> #264F78 13075; edges #1A1A1A / #464646.
- **F-28 DONE.** Registry search status bar: #F0F0F0 6526 -> #2D2D2D 6517, edges #101010 / #3A3A3A, text #F0F0F0.
- **F-29 DONE.** DB Viewer glyphs: #000400 21 px -> 0, light glyph #DADADA.
- **F-30 DONE.** Undelete list scrollbar: #F0F0F0 8734 -> #171717 9351, frame #555555.
- **F-31 DONE.** Renamer *New Name* #969696 on #383838 (3.96:1); the whole preview present.
- **F-32 DONE (artefact confirmed).** y 300, x 502: window DC (`filecomp-window-surface`) #1A1A1A on HEAD0 and fixed;
  PrintWindow #A0A0A0 on both. The live capture of after7 is dark in PrintWindow too.
- **F-33 inbox confirmed.** `dbviewer-menu-3` unchanged.
- **F-34 artefact confirmed.** `pictview-menu-1` / `-3` Dark complete down to *Exit*, identical to before3.
- **F-35 next item confirmed.** File Comparator configuration pages 1-2 Dark not judged.

---

## Previous iteration (check_2_a, check_2_b)

| item | verdict | evidence |
|---|---|---|
| C-1 (A sev 9, B sev 9): Viewers / External Archivers Locations strips, Default | **verified** | after7: every Configuration page has OK / Cancel / Help; `gate512.control_blank` on before3 -> after7 Viewers: []. Not a regression: same rate on both builds (10 in 7 HEAD0 runs, 14 in 10 fixed runs), STRIP rows on both builds, window DC holds the buttons with nothing pending (*Content*) |
| C-2 (A, B): `ftp-dlg-connect` Default lower half | **verified** | after7 Default pixel-identical to before3 (0 px); Dark whole, password masked |
| S-1 (A sev 9, B): Plugins Manager, Change Attributes | **verified** | dg ABAB 1.043 / 1.049, under +10 % and 1 ms; p6 ABAB has no window over the threshold |
| S-1 (B): round 3 speed proven by one pair | **verified** | p6: two pairs, 1.019 / 1.005, same build 1.001 |
| N-2 (A, B): the gate cannot see a missing strip | **verified** | CONTROL gate present; run read-only on before2 -> after5 it lists Viewers (OK, Cancel, Help, grip), External Archivers Locations (Cancel, Help, grip), `ftp-dlg-connect` (13 controls); before3 -> after6 Hot Paths. My stricter sweep (75 % edges, ink, label ends) found nothing the gate missed |
| F-03 (B sev 2): 17-px segment over the scrollbar column | **verified** | window DC y50: 0 light px in both viewers (after5: 17) |
| FTP disabled Password shown as text (A sev 3) | **verified** | `ftp-dlg-connect__dark`: a row of bullets, no plain text (before3: `anonymous@example.com`) |
| Round 3 regression (black / shifted buttons, cut labels) | **verified gone** | no label end moved against before2; no new black area |
| N-3 / B: viewer light row in PrintWindow | still present, sev 1 | see N3A-2 |
| N-4 (B): disabled time-picker spin keeps the enabled look | still present, sev 1, Inbox | `core-dlg-find-advanced__dark` disabled spins #383838 with #F0F0F0 arrows |
| F-17 note: ClearType fringes of disabled combo text | still present, sev 1, Inbox | #868664 68 px |
| Code View / MD View live switch | still present, sev 3, Inbox (also HEAD0) | `codeview-live-1-dark` |
| "Allow only one instance ... at one time" cut | pre-existing, sev 2, Inbox | identical on HEAD0, both themes |

---

## Default

No Default drawing change caused by the code. Per-control check before2 -> after7: 0 flags. Every pixel difference
is classified in *Content* (cue state, data, capture method, HEAD0's own partial captures). The native popups that
are partial in PrintWindow are pixel-identical to HEAD0 in their `-surface` and `-wmprint` captures, and HEAD0 shows
the same PrintWindow mechanism. Default timing unchanged. G1 holds.

---

## New defects

None of severity 4 or more. Three non-blocking items:

### N3A-1 (severity 2, probe) The window-DC retake drops the window caption from the capture
- Where: `captures_after7/core-config-tabs__default.png`, `core-config-viewers__default.png` (the two captures
  retaken by `Fix-Unpainted`).
- What: the title bar and the 8-px frame show the desktop wallpaper (pixel (350,15) #2C89B8 instead of the caption
  #F3F3F3); 38,700 px differ from before2, all outside the client. The client area (8..693 x 31..742) is
  pixel-identical to before2.
- Why wrong: a checker cannot see the caption in these captures, and a whole-image gate counts them as changed.
- Proposal: replace only the client area from the window DC (as the `FxTruthful` path does), or keep the PrintWindow
  frame around it. The detector also flags small or disabled push buttons (Command Shell's 20x20 browse button,
  SFTP's 614) and writes "still unpainted" next to a capture identical to HEAD0: skip disabled buttons and buttons
  under 30 px wide.

### N3A-2 (severity 1, Inbox) The viewers' PrintWindow capture keeps a light row under the menu bar
- Where: `core-viewer-window__dark` and `peviewer-window__dark` (after7): y 50, x 8-991, #F0F0F0 x984 (VIEW-LINE
  rows: 967 px).
- The window DC is clean in both (0 px). `addressed_4.md` says the internal viewer's PrintWindow capture lost the row.
  That holds for after6 only; in after7 it is back. It is a stale-frame effect of PrintWindow, not what the user sees.
  It was already listed for the Inbox.

### N3A-3 (severity 2, Inbox) Per-paint remap of a disabled checkbox label
- Where: Plugins Manager, control 2621 (dg diag): 0.23 -> 0.46 ms per paint; similar for the 511 remap of disabled
  time pickers.
- The whole dialogs stay inside the gate (+4 % / +5 %), so this does not block. But rule 2 asks to cache a remap that
  cannot be avoided, and to draw directly where possible.
- Proposal: draw the disabled label directly in `COLOR_GRAYTEXT`, or cache the remapped label per (size, text,
  state).

---

Summary:
- Content losses: none, in either theme. Inventory identical in 820 pairs. The strip state is measured as equal on both
  builds, and after7 holds every strip.
- Speed regressions: none. p6 ABAB 1.006 with no window over the threshold; dg ABAB 1.04 / 1.05. The gate's PERF rows
  are load in single passes.
- F-nn:
  - DONE 27: F-01 .. F-05, F-07 .. F-20, F-25 .. F-32;
  - statuses confirmed 8: F-06, F-21, F-22, F-23, F-24, F-33, F-34, F-35;
  - RETURN 0.
- Previous iteration: C-1, C-2, S-1, N-2, F-03, the password field and the round-3 regression are all verified. The
  severity 1-3 leftovers stay for the Inbox.
- Default: unchanged.
- New defects: N3A-1 (2, probe), N3A-2 (1), N3A-3 (2). No finding of severity 4 or more.

ITERATION PASS
