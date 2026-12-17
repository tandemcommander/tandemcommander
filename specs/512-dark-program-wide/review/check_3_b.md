# Checker report check_3_b - feature 512, iteration 3, checker B

Material judged:
- `probe/captures_after7/`: build 20:43, code of `523ff280`, committed in `dacd8c1e`. Includes `index*.tsv`, `inventory/`,
  `perf.tsv`, `gate.md`, `result_after7_core.txt` and `result_after7_plugins.txt`.
- Baselines (HEAD0 `a3e853aa`):
  - `captures_before3/` and `captures_before2/` for content and speed;
  - `captures_before/` (the original assessment) for the history of each finding.
- `captures_after6/` and `captures_after5/`: the same code and the round 3 code. Used to locate what changed.
- Control runs, recomputed by me:
  - `p6h1 p6f1 p6h2 p6f2` (Dark);
  - `st5*` and `sth1 stf1 sth2 stf2` (Default);
  - `result_diag_dg[hf][12].txt`;
  - the STRIP rows of `result_st[fh][12]_core.txt`, `result_after6_core.txt` and `result_after7_core.txt`.
- Reports: `review/addressed_4.md` (plus `addressed_1..3`); `fix-log.md` from *Checker iteration 2 returned* to the end;
  `check_2_a.md` and `check_2_b.md`.

I read `maintainer-rules-content-first.md` in full and applied it in its order: content, then speed, then colours.

What I did not do:
- I did not run the program or any probe.
- I did not read `check_3_a.md`.
- I wrote nothing in the repository except this file.

Scratch work is in `%TEMP%\c512_3B\`:
- `gate.py`: `gate512.py` with its output redirected to the scratch folder. I ran it before3->after7, before2->after7
  and before3->before2.
- `content.py`: per pair, the full inventory as a multiset of every row (top and child, visible or not, class / id /
  text / rect). It also computes the pixel diff and its bounding box, and for every visible child of the captured
  window:
  - edges;
  - text-like ink (Dark L >= 120, Default L <= 90, rect inset 3 px);
  - first and last ink column.
  It flags edges < 75 %, ink < 85 %, and a first / last column moved by more than 1 px. I ran it before3->after7,
  before2->after7, before2->before3 (HEAD0 noise) and after5->after7.
- `edgecmp.py`: every after7 capture against before2, before3 and after6, flagged under 92 % of the edges.
- `btnring.py`: the ring colour of every push button (height 21-26 px) in every Dark capture.
- `lab.py`: disabled-label brightness per Button.
- `samp.py` / `cnt.py`: colour sampling and WCAG 2 contrast.
- `pw.py`: per-window timing tables across runs.
- `pair.py`: side-by-side zoomed sheets (about 45 viewed).

---

## Content

**No content loss found in either theme.**

How I checked:

1. **Gate re-run.** `gate.py before3 after7` reproduces the committed `gate.md` byte for byte.
   - BLANK 7, INVENTORY 0, CONTROL 1, MISSING 0.
   - before2->after7: BLANK 3, INVENTORY 2, CONTROL **0**, MISSING 0. The 2 INVENTORY rows are the About box's date
     text, "checked 16. / 17. prosince 2026": data.
   - HEAD0 against HEAD0 (before3->before2) has CONTROL 5. The Configuration strips of *History*, *Language* and
     *Tree View* are missing in Default, and *Tree View* in **Dark** too. HEAD0 itself loses strips (see C-1 below).
2. **Full inventory (stricter than the gate).** I compared every row, top and child, visible or not, on class / id /
   text / rect, before3->after7 and before2->after7, 820 / 787 pairs. 0 child windows lost, added, re-texted, hidden or
   moved in either theme. The only differences:
   - the `#32768` popup rectangles of the converted owner-drawn viewer, File Comparator and Disk Map popups (F-03,
     narrower). Every item is present: `core-viewer-menu-view` and `filecomp-menu-view` were read item by item against
     before3, including shortcuts, checks, radios and arrows. All after5->after7 popups are pixel-identical;
   - `SysShadow` windows;
   - `core-menu-files-new(-parent)` Default listing 2 more `PopupMenuClass` tops. The capture is pixel-identical to
     before3, so this is only the moment the inventory was written.
3. **Per-control ink / edges.**
   - before2->after7: 144 Dark flags, 0 Default flags. Each was looked at or explained:
     - checked-box accent fill gone (F-09): about 65 ink px per checked box, which also lowers the containing group
       box's ink;
     - white / #9B9B9B / #828790 frames now L1 (F-12, F-13): list boxes, read-only fields, tab sheets with framed
       lists;
     - date pickers and spins (F-14, F-15);
     - drive chips (F-08), DB Viewer grid (F-25, F-26), Disk Map path bar (F-27), Registry status bar (F-28);
     - the size grip's corner (first ink column 0 -> 3, the Help button's light corner pixel; the dots are unchanged);
     - the caret visible in one HEAD0 capture (`core-dlg-createdir`, `core-config-general-edit-focused`).
   - before3->after7 adds 39 flags. All are keyboard-cue state: before3 drew focus rectangles / underlines and after7
     does not, or the reverse. Examples I viewed: *Yes* of `core-dlg-delete`, *Close* of `core-dlg-about`, OK of
     `pictview-dlg-zoom` (Default), the Git Client *Commit* tab (focus box in before3 and after7, not in before2; the
     selected tab's underline is present in all).
   - No checkbox, radio, push button or static label ends earlier than in either baseline. The four LASTCOL flags on
     group boxes and tab sheets were viewed:
     - *Language*, *Associated Archivers*, DB Viewer *Font*: the light read-only field / list frame became L1;
     - the FTP / Git Client sheets: framed fields and lists inside the tab rect.

     Every text is whole.
4. **Pixel sweep after5->after7.** 749 of 820 captures are identical. Every core Configuration page in Dark is among
   them. The others differ in:
   - data (times, free space, hashes);
   - the F-03 17-px segment (3 captures, exactly x 975-991, y 50);
   - the FTP password mask;
   - the window-DC retakes (below);
   - the Default `-surface` backgrounds (N-B below);
   - the Default PrintWindow popups (below).
5. **Default captures that differ from before2.** I classified all 51 by bounding box and zoom.
   - HEAD0's own partial captures, where after7 holds more:
     - `codeview-menu-view-sub-encoding`: before2 / before3 are empty, after7 has the whole encoding list;
     - the *History* / *Language* / *Tree View* strips;
     - *Exit* in `core-menu-files`.
   - Data: panels, Renamer, Undelete, Disk Map, Git Client, the clocks of Change Attributes / Find Advanced.
   - Caption activation: `core-viewer-window` Default is active in after3 / 5 / 6 / 7 and inactive in before / 2 / 3.
     The Dark captures of both builds alternate. See N-D.
   - The submenu arrow of a popup's last item, 16 px. A known timing effect, also on HEAD0.
6. **Native Default popups partial in the PrintWindow capture only.** The gate lists `gitclient-menu-actions`,
   `mdview-menu-view-sub-color-scheme` and `peviewer-menu-convert`. It **missed two**, found by `edgecmp.py`:
   - `mdview-menu-view__default`: edges 5645 -> 4614. *Refresh F5* and *Automatic Refresh* are missing;
   - `mdview-menu-view-selected-color-scheme__default`: edges 6657 -> 5626.

   For all five I checked the second methods: the `-surface` and `-wmprint` captures of the same run have exactly
   before3's edge counts (11716 / 5645 / 6657 / 6197 / 24305). after6's PrintWindow capture of the same build is
   complete too. Under rule 2 (a second capture method plus the inventory), the content is there. Not a loss, but the
   gate's BLANK list is not the full list (N-C).
7. **The three window-DC retakes** (`Fix-Unpainted`, notes in `index.tsv`):
   - `core-config-tabs` Default and `core-config-viewers` Default have OK / Cancel / Help painted (edges 466 / 549 /
     501, equal to before2 / before3), and every child is present.

     The retake has **no title bar**: "Configuration" and the close button are missing, and the background shows
     through. The non-client caption is DWM's, not in the window DC. It is not a program loss, because the inventory has
     the top `#32770 "Configuration"` visible. It is a material gap (N-B).
   - `core-config-command-shell` Default and `sftp-dlg-connect` Default keep the note "1 push button unpainted, still
     after 3 tries". It is the 20 x 20 `...` button 6231 and the 27 x 20 button 614. Both have exactly 15 edges in
     before2, before3, after6 and after7: a false alarm of the detector, identical on both builds.
8. **Live switch.** I compared every `*-live-*` capture with before3:
   - Code View, MD View, PictView and Find `-live-0` / `-live-2`, and `core-live-config-*`, are pixel-identical. The
     switch back leaves nothing behind (G1);
   - `filecomp-live-1-dark` (viewed) and `intviewer-live-1-dark` are converted with the same content.

   Code View / MD View `-live-1-dark` stay light (VIEW-LINE rows #FFFFFF bar). This is known, also on HEAD0, severity 3,
   Inbox.

---

## Speed

**No window is slower than HEAD0 under the same conditions by more than +10 % and 1 ms. Default is unchanged.**

My recomputation from the probe folder:

| measurement | runs | result |
|---|---|---|
| Dark, config + menus + dialogs + states, 90 windows | `perfcmp512.py p6h1,p6h2 p6f1,p6f2 dark` | median mean ratio **1.006**, best-of 1.006; pairs 1.019 / 1.005; same build 1.001; **no window over the best-of threshold** |
| Change Attributes, 9 whole-dialog repaints | `diagcmp512.py dgh1,dgh2 dgf1,dgf2` | 10.62 / 10.57 -> 11.23 / 11.00 ms = **1.049** (+0.52 ms) |
| Plugins Manager, 9 whole-dialog repaints | same | 12.81 / 12.95 -> 13.49 / 13.37 ms = **1.043** (+0.55 ms) |
| Default states | `perfcmp512.py st5h1,st5h2 st5f1,st5f2 default` | 0.873; no window over the threshold |
| Default, main + menus + config, 58 windows | `perfcmp512.py sth1,sth2 stf1,stf2 default` | 1.099. Not a valid pair: `stf2` is a loaded run (stf2 / stf1 **1.163**, stf2 / sth2 1.274, while stf1 / sth1 1.019 and stf1 / sth2 0.944). HEAD0 itself scatters as much in these runs (sth1 *Internal Viewer* 38.75 ms) |
| Default, whole run, single pass | `perfcmp512.py before2 after7 default` | **1.007** over 142 windows. Per window, after7 equals before2, e.g. Viewers 14.21 / 14.48, Icon Overlays 9.26 / 9.25, Hot Paths 12.13 / 12.32, main window 12.74 / 14.99 |

Windows listed in earlier iterations, now measured:

| window | HEAD0 | fixed | result |
|---|---|---|---|
| `core-state-checkbox-indeterminate` Dark | p6h 10.22 / 10.14 | p6f 10.86 / 10.79 | +6.4 %, +0.65 ms |
| `core-dlg-pluginsmgr` Dark | p6h 14.15 / 12.21 | p6f 13.03 / 13.01 | -1 %; dg 1.043 |
| `core-dlg-changeattr` Dark | p6h 9.95 / 10.11 | p6f 11.50 / 10.59 | mean +10.1 % / +1.02 ms, borderline. Best-of +6.4 % / +0.64 ms. The 9-repaint dg ABAB, the finer measurement, gives 1.049 |
| `core-menu-help` Default | before2 5.53 | after7 5.64 | settled |

Per control, the largest single costs (dg):
- the disabled checkbox of Plugins Manager (2621): 0.23 -> 0.46 ms;
- the list-view header of Plugins Manager: 0.34 -> 0.49 ms;
- the disabled time pickers of Change Attributes: +0.07 to +0.23 ms.

All of these are inside the whole-dialog +10 %.

### The PERF gate rows (39), and an observation I could not close from the material

The gate's 39 rows are single passes.
- In **after7**, the Dark config section is broadly slow against p6 (same build, 10 minutes earlier, config-only
  order). Examples: General 25.80 vs 11.46 / 12.00, Views 32.02 vs 14.15 / 14.07, User Menu 23.79 vs 11.70 / 11.92.
- In **after6**, a broad set is slow: config, and the states section at 1.3-1.4x including the list boxes.

It looks like load, not a code path:
- In after7, pages without any checkbox are slow too: *Viewers and Editors* 1.63x, *Command Shell* 1.34x, *Security*
  1.31x. Meanwhile *Keyboard* is 1.00x and *Colors*, with 7 checkboxes, is 1.06x.
- The dialogs section right after is at 0.95-1.05x (Plugins Manager 1.01, Change Attributes 1.05).
- The Default pass of the same run is at before2 level.
- The code changed since after5, whose full run was at HEAD0 level, touches only the viewer's menu-bar row and
  disabled password edits (`git diff 0040793f dacd8c1e -- src`).

One gap remains in "same conditions":
- No HEAD0 run exists in the **full-run order** (main, menus, then config) with the after6 / after7 probe
  (`FxSettle`, `Fix-Unpainted`).
- The p6 ABAB runs config first.

Per the maintainer's rule, the ABAB is the measurement, and it is clean. So I do not return this. I recommend one ABAB
in the full-run order (`-Only main,menus,config -Themes Dark`, HEAD0 / fixed alternating) before the close, to remove
the last doubt.

---

## Findings F-01 .. F-35

Colours sampled in after7, against before3 (HEAD0).

### Package I1
- **F-01 DONE.** Arrow column of `codeview` / `mdview` / `gitclient-menu-{repository,actions}-surface`:
  - #000000 16 -> **0 px**;
  - arrows #F0F0F0 (+16 px), 12.08:1 on #2D2D2D;
  - the disabled *Resolve Conflicts* arrow #969696, 4.66:1;
  - selected row #FFFFFF on #264F78, 8.50:1.
- **F-02 DONE.** Row y 50, x 8-992: `codeview-window(-surface)` and `mdview-window(-surface)` #F0F0F0 x984 ->
  **#2D2D2D x984**, in both capture methods (VIEW-LINE rows agree).
- **F-03 DONE on screen** (the iteration 2 RETURN of B is fixed).
  - Bars and popups: the bar is #2D2D2D. 84 converted popups (internal viewer = PE Viewer, File Comparator, Disk Map)
    have the face #2D2D2D, text #F0F0F0, selection #264F78 and separators #1A1A1A / #464646, with every item present.
  - Row y 50 in the window DC: `core-viewer-window-surface`, `peviewer-window-surface`, `filecomp-*` and `diskmap-*`
    are **#2D2D2D x984**, including x 975-991 over the scrollbar column. The after5->after7 diff is exactly those 17
    px. `intviewer-live-1-dark` is #2D2D2D x984 too.
  - Still there, severity 1, Inbox: the **PrintWindow** captures `core-viewer-window__dark` and `peviewer-window__dark`
    keep #F0F0F0 x984 at y 50 (VIEW-LINE-viewer / -peviewer PrintWindow 967 px; the window DC 0).

    The internal viewer's PrintWindow capture was clean in after6 and is light again in after7. The fix-log's claim "the
    internal viewer's PrintWindow capture lost its 984-px light row" therefore holds for one run only. The row is not
    painted in the `WM_PRINT` path reliably. Not on screen.
- **F-04 DONE.** The one-row #3A3A3A separators (326 / 489 / 988 / 1076 px) became the pair #1A1A1A + #464646 (the same
  counts) in Code View, MD View and Git Client.
- **F-05 DONE.** *Show Remote Branches* (x 553-568, y 150-166): #264F78 78 px / #FFFFFF -> #383838 51 / #969696 18 /
  #F0F0F0 19.
- **F-06 inbox confirmed.** The native frame #A0A0A0 is unchanged (766 px in `codeview-menu-view-surface`). The
  converted F-03 popups have the same native frame, which is consistent with F-06.

### Package I2
- **F-07 DONE.** `core-config-confirmations` Dark: #000000 in the page 5888 -> 152. The rest is the warning icon's
  outline. Every row has its glyph, and the checked / unchecked states match Default row for row (viewed).
- **F-08 DONE.** The visible-drive strip:
  - chips #F0F0F0 4368 px -> **0**;
  - on-chips #2D2D2D (3193 px) on #383838, letters light;
  - frame #828790 / #FFFFFF -> #555555 / #383838.

  Chip on input is 1.17:1, a subtle chip as in Default; the letter colour carries the state as the palette says.
- **F-09 DONE.** `core-config-general-checkbox-checked`: #60CDFF 153 -> 0. Fill #383838, border #969696 (4.66:1), mark
  #F0F0F0.
  - Indeterminate: the bar #F0F0F0.
  - Disabled checked: fill #2D2D2D, border and mark #969696.
  - Unchecked: #242424 / #AAAAAA -> #383838 / #969696.
  - A scan of every after7 Dark capture for #60CDFF finds 32 files. Each has exactly 444 px: the Configuration tree's
    focus frame (F-22, inbox). In before3 it was 67 files and 34237 px.
- **F-10 DONE.** Pixels brighter than #969696 in the labels, before3 -> after7:

  | where | labels | before3 | after7 |
  |---|---|---|---|
  | User Menu | *Submenu* / *Separator* / *Execute through shell* / *Open shell window* / *Close shell window* / *Show item in User Menu bar* | 106 / 118 / 253 / 201 / 200 / 295 | **0** each, brightest #969696 |
  | Packers | *Support long names* / *Need list ... ANSI* / *Pack ... then delete* | 229 / 373 / 463 | **0** |
  | FTP Connect | *Save password* | 167 | **0** |
  | Plugins Manager | the disabled checkbox (2621) | 536 | **0** |

  See N-E for the disabled **push button** *Change Icon...* next to them.
- **F-11 DONE.**
  - Hot Paths: the glyph, icon and text in the same columns as HEAD0 (viewed 3x).
  - `core-dlg-import-groups`: the glyphs #383838 / #969696 / #F0F0F0, and "...server typ..." ellipsized as HEAD0.
- **F-12 DONE.** The first ring row of each field:

  | field | rest | focused |
  |---|---|---|
  | General edit | #9B9B9B -> **#555555** | #FFFFFF -> **#969696** |
  | Panels combo / state drop-list | #9B9B9B -> **#555555** | #9B9B9B -> **#969696** (the drop-list now has a focus cue) |
  | Create Directory combo (focused) | - | #FFFFFF -> #969696 |

  The inner ring stays #383838 / #333333.
- **F-13 DONE.** The Configuration tree's outer frame #828790 (1750 px) -> #555555 (1750 px). #828790 is left only in
  `core-live-config-to-dark` (F-24). #9B9B9B rings are left only in the live Code View / MD View and PictView window
  (light by design), and in *Confirm Delete* (F-18 RETURN below).
- **F-14 DONE.** `core-state-spin-rest`: #FAFAFA 133 / #ABADB3 54 -> #383838 348 / #555555 130, arrows #F0F0F0.
- **F-15 DONE.** Change Attributes / Find Advanced:
  - one flat glyph, no doubled digits, no #FFE8B9 / #B9E8FF fringes (zoom 3x);
  - date-picker border #8A8A8A -> #555555;
  - the disabled time picker: fill #2D2D2D, border #464646, text #969696.
- **F-16 DONE.** The GROUP rows (12 core pages, plug-ins) read frame #555555, 1.85:1. My crops agree, and #101010
  etched frames are gone from every group box. The #101010 still present (216-1079 px per capture) is the sunken
  header statics and list title strips, a different control kind (see N-F).
- **F-17 DONE.** `core-state-combo-disabled`:
  - face #333333 -> #2D2D2D, border #404040 -> #464646;
  - text core #969696, with remapped ClearType fringes #868664 (3.68:1).

  The fringe note of iteration 2 (severity 1, Inbox) stands.
- **F-18 RETURN, severity 2.**
  - Done: across every Dark capture with an inventory, 215 push buttons read the rest ring **#555555** and 97 read
    **#969696** (default or focused). Disabled buttons read #464646, and the CButton owner-drawn ones are flat (F-19).
    `core-state-button-*`: #FFFFFF -> #969696.
  - Still wrong: **the program's own *Confirm Delete* box** (`captures_after7/core-dlg-delete__dark.png`, Yes 162,119,
    No 243,119):
    - the default *Yes* keeps a **#FFFFFF** ring, 13.77:1 on #2D2D2D;
    - *No* keeps **#9B9B9B** (4.96:1).

    It is the same in after5 / after6 / after7 and on HEAD0, so the push-button rule is not applied to this dialog.
    It is one of the most frequently shown dialogs, and the palette decision R2 makes every push button L1 / L2.
  - Proposal: find why this dialog misses the push-button subclass, then check the program's other own Yes / No / OK
    boxes, of which no other is in the material. For example, it may be created through a path that skips
    `ThemeApplyToDialog`, or themed before its buttons exist.
- **F-19 DONE.**
  - Copy *Options* ▾: a flat 1-px L1 rectangle on every side (#555555), no bevel.
  - Appearance / Internal Viewer / DB Viewer / File Comparator *Font* ▸, the PictView colour buttons, FTP *Other* ▸ and
    *Add...* ▾, and Renamer *Rename*: flat (zoomed).
- **F-20 DONE by code at 96 DPI.** `ThemeDpiScaleInset` (`themes_controls.h:556`) is used by the sheet tab painter
  (`themes.cpp:2551`). The 150 % captures are NOT DRIVEN (no DPI seam) and owed to a person.
- **F-21 limit, F-22 inbox, F-23 inbox: confirmed.** The #0078D7 text and list-box selection are unchanged (e.g.
  `core-dlg-import-source`). The tree focus frame #60CDFF 444 px and the list-view selection are unchanged, and so
  are the Colors samples.
- **F-24 artefact confirmed.** `core-live-config-to-dark__dark` is pixel-identical to before3 and before2.

### Package I3
- **F-25 DONE.** DB Viewer: #B6BED2 871 px -> 0; #264F78 76 -> 947 px.
- **F-26 DONE.** DB Viewer: #F0F0F0 26457 / #E3E3E3 1617 / #A0A0A0 1642 -> 211 / 0 / 0; the track #171717 26700 px.
- **F-27 DONE.** Disk Map path bar (8,52,992,76): #99B4D1 13075 -> #264F78 13075, with #2D2D2D edges.
- **F-28 DONE.** Registry search status bar: #F0F0F0 6526 / #000000 222 / #FFFFFF 516 -> face #2D2D2D 6517, text
  #F0F0F0 222. The text is cut at the same column on HEAD0 in both themes; this is pre-existing.
- **F-29 DONE.** DB Viewer toolbar #000400 267 -> 0.
- **F-30 DONE.** Undelete: #F0F0F0 10855 -> 2177, track #171717 9351 px, thumb #858585 1134 -> 4. All 7 disk rows
  are present (viewed).
- **F-31 DONE.** Renamer *New Name* #6D6D6D (2.27:1) -> #969696 on #383838 (3.96:1); Original Name light. All three
  preview rows are complete, with date, time and path, in after7.
- **F-32 artefact confirmed.** In `filecomp-window-surface__dark` (window DC) the #A0A0A0 / #FFFFFF pixels are only
  toolbar glyph pixels (y 60-67). The right pane frame (x 502 #A0A0A0, x 991 #FFFFFF) exists only in the PrintWindow
  capture.
- **F-33 inbox, now improved.** `dbviewer-menu-1-sub-row3`: the *First / Last* glyphs #00309C (1.25:1) -> #5978BF
  (3.19:1) in after7 and after6. The item can be closed or re-judged at triage.
- **F-34 artefact confirmed.** `pictview-menu-1` / `-3` and `dbviewer-menu-1` have the same size in both themes and
  in before / before3 / after7, complete down to *Exit*.
- **F-35 next item confirmed.** `filecomp-config-1/2` Dark are still NOT DRIVEN: the page blocks a repaint for 15 s, as
  on HEAD0.

---

## Previous iteration

| item (checker) | verdict | evidence |
|---|---|---|
| **C-1** OK / Cancel / Help unpainted, Default Configuration (A sev 9, B sev 9) | **verified fixed in the material; the cause is measured on both builds** | The STRIP rows read the same on both builds: capture 0 edges, window DC a moment later 202 / 296 / 248, nothing pending, and the same after a repaint of the button alone. HEAD0 sth1 1/30 (Packers), sth2 1/30 (Alternate Viewers); fixed stf1 1/30, stf2 0/30, after6 1/30. Independently, my gate run before3->before2 (HEAD0 against HEAD0) finds HEAD0's before2 lost the strip on *History*, *Language*, *Tree View* Default **and *Tree View* Dark**. after7: CONTROL 0 against before2, STRIP-SUMMARY 0/30 in both themes, and every strip painted (466 / 549 / 501 edges). The two retaken captures lose their DWM caption (N-B) |
| **C-2** `ftp-dlg-connect` Default lower half (A, B) | **verified** | after7 is complete. Per-control edges equal before2 / before3 for all 12 buttons, the Password field and *Advanced...*. No retake note |
| **S-1** Plugins Manager +20 %, Change Attributes +14 % (A sev 9) | **verified** | dg ABAB 1.043 / 1.049; p6 Plugins Manager -1 %; Change Attributes borderline on 2-sample means, settled by dg (*Speed*) |
| **S-1** round 3 speed on one pair only (B) | **verified** | p6 ABAB 1.006, no window over the best-of threshold. See the full-run-order observation under *Speed* |
| **N-2** the gate is blind to a missing strip (A, B sev 4) | **verified** | The CONTROL gate exists. Run on HEAD0 against HEAD0 it lists the 4 missing strips (before3->before2), so it catches what it was built for. Remaining gap (BLANK misses 2 partial popups): N-C, severity 2 |
| **F-03** 17-px segment over the scrollbar column (B sev 2) | **verified fixed** on screen; the PrintWindow light row remains (severity 1, Inbox) | see F-03 |
| N-5 (B) = the F-03 segment | verified fixed | as above |
| FTP disabled Password shows its text (A sev 2-3) | **verified fixed** | `ftp-dlg-connect__dark` shows bullets; before3 / after5 showed the e-mail |
| N-3 viewer light row in PrintWindow (B sev 1) | still present, Inbox | `core-viewer-window__dark`, `peviewer-window__dark` y 50 |
| N-4 disabled time-picker spin keeps the enabled look (B sev 1) | partly: the arrows are now #969696 | The spin fill stays #383838 with a #555555 outline inside a #2D2D2D / #464646 disabled field (`core-dlg-changeattr__dark` 258,145). Severity 1, Inbox |
| F-17 ClearType fringes on disabled combo text (A sev 1) | still present, Inbox | #868664 fringes |
| Code View / MD View live switch (A, B sev 3) | still present, as on HEAD0, Inbox | `codeview-live-1-dark` / `mdview-live-1-dark` light |
| iteration 1 items (list checkbox cell geometry, autoconfig status bar, ftp-config-0-general speed, ctx-panel-item, F-10, F-11, live switch) | still done | F-10 / F-11 above. `core-dlg-autoconfig` Default is identical to before2. `ftp-config-0-general` Dark 4.93 ms vs HEAD0 7.75. `core-ctx-panel-item`: shell menu with data-dependent timing; the popup code (`menu3.cpp`) is untouched by 512 |

---

## Default

- 353 or more Default pairs are pixel-identical to before2. All 51 that differ are classified under *Content* item 5:
  data, caption activation, HEAD0's own partial captures, the PrintWindow-only popups proven by their siblings, and the
  window-DC retakes. **No Default drawing change caused by the code.**
- DEFAULT-SAME rows agree.
- Default speed is unchanged (before2 -> after7 1.007, st5 0.873; sth / stf invalid as a pair, see *Speed*).
- G1: no RETURN.

---

## New defects

### N-A (= F-18 RETURN, severity 2) *Confirm Delete* keeps Windows' white default-button ring in Dark
- Where: `captures_after7/core-dlg-delete__dark.png`, also in after5 and after6.
- Measured: *Yes* row 120 x 170-230 is #FFFFFF (13.77:1 on #2D2D2D); *No* is #9B9B9B. Every other dialog's buttons
  read #555555 / #969696.
- Why wrong: palette 1.4 and decision R2. This one dialog has the look F-18 removed elsewhere. It is not a loss.
- Proposal: see F-18. Fix it in this feature (severity <= 5) or send it to the Inbox.

### N-B (severity 3, material and privacy; a step for the maintainer) The after7 material contains the maintainer's real desktop, and two retakes lack their title bar
- Where:
  - `captures_after7/{codeview,mdview,diskmap,filecomp,peviewer,gitclient}-window-surface__default.png`: the frame
    and caption areas show the live screen behind the window, a browser window with **readable tab titles** and desktop
    icons, instead of the wallpaper of after6;
  - `core-config-viewers__default.png` and `core-config-tabs__default.png` (the `Fix-Unpainted` retakes from the window
    DC): no "Configuration" caption or close button, and the background shows through. Found by comparing the left
    8-px band with after6: 8 captures, 4599-5034 px each.
- Why it matters:
  - the files are committed in `dacd8c1e`. Nothing is pushed, but they would publish part of the maintainer's screen;
  - the retakes are not whole-window captures.

  It is not a program defect.
- Proposal:
  - Crop `-surface` and window-DC captures to the client area, or mask the non-client area.
  - Check / replace these 8 PNGs before anything is pushed.

### N-C (severity 2, tooling) The BLANK gate misses partial popups between 70 % and 92 % of the edges
- Where: `mdview-menu-view__default` (5645 -> 4614: *Refresh* and *Automatic Refresh* missing in the PrintWindow
  capture) and `mdview-menu-view-selected-color-scheme__default` (6657 -> 5626) are not in `gate.md`.
- Why it matters: the gate's list is presented as complete (rule 4, "the full list"). Here the siblings prove the
  content (see *Content* item 6), but the gate would have hidden a real loss of two menu items.
- Proposal: compare each popup capture with its `-surface` / `-wmprint` sibling, and list any capture below about
  95 % of the best sibling or baseline.

### N-D (severity 1, observation) The internal viewer opens active in Default on the fixed build, inactive on HEAD0
- `core-viewer-window__default`, caption at row 10:
  - before, before2 and before3: inactive, #929292 glyphs;
  - after3, after5, after6 and after7: active, #000000.
- Dark alternates on both builds: before2 / after6 inactive, before3 / after7 active.
- No drawing change. Possibly the probe or an activation-order difference. An active viewer after F3 is the expected
  behaviour.
- A person may confirm in passing. Not a regression of content.

### N-E (severity 2, pre-existing, consistency) A disabled push button reads #CCCCCC next to #969696 disabled checkbox labels
- Where: `core-config-user-menu__dark`, *Change Icon...* (588,540,683,563), disabled.
- Measured: text #CCCCCC on #333333 (7.87:1). The border was fixed to #464646 per 1.4. In the same row, the disabled
  *Submenu* / *Separator* labels are now #969696, so the disabled button now looks more enabled than its neighbours.
  In Default it is greyed.
- It is the same on HEAD0. Palette 1.4 says "text as Windows", so this is not a RETURN of F-10.
- Proposal: an Inbox item. Draw disabled push-button text `COLOR_GRAYTEXT` (the push-button subclass already paints
  this control).

### N-F (severity 1, observation) Sunken header statics keep the etched #101010 / #3A3A3A edge
- Where: Plugins Manager *Installed Plugins* caption (16,38), the edit-list title strips of Viewers / Editors / User
  Menu (row 71, 442 px), the Find toolbar strip (row 282) and the Autoconfiguration title.
- What: the 1.38:1 dark etched edge that F-16 replaced on group boxes and separators. It is the same control role
  ("structure line").
- Not in any finding, and unchanged from HEAD0.
- Proposal: an Inbox item, or let the F-16 rule cover sunken statics.

### Severity 1-3 list (non-blocking, Inbox at the close)
- F-18 / N-A (2).
- N-B (3; the maintainer should act before publishing).
- N-C (2).
- N-E (2).
- N-D (1).
- N-F (1).
- F-03 PrintWindow row (1).
- N-4 spin fill (1).
- F-17 fringes (1).
- Code View / MD View live switch (3, pre-existing).

No regression found:
- no clipped, shifted or cut label;
- no black or unpainted button;
- no missing tree item, list row, tab or menu item;
- no wrong colour beyond the items above.

---

Summary:
- **Content losses:** none, in either theme. The checks:
  - full inventory: 0 differences against before2 and before3;
  - CONTROL 0 against before2;
  - per-control ink and edges explained one by one;
  - the five partial Default popups are PrintWindow-only, proven by their `-surface` / `-wmprint` siblings and after6;
  - the strip state of C-1 is measured on HEAD0 too.
- **Speed regressions:** none under the same conditions:
  - p6 ABAB 1.006;
  - dg 1.049 / 1.043;
  - Default whole run 1.007.

  One open point: the after6 / after7 full runs are slow in the Dark config section, which looks like load. A full-run-
  order ABAB would close it (recommended).
- **F-nn:**
  - DONE 25: F-01..F-05, F-07..F-17, F-19, F-20 (96 DPI), F-25..F-31.
  - RETURN 1: F-18, severity 2 (*Confirm Delete*).
  - Statuses confirmed 9: F-06, F-21..F-24, F-32..F-35 (F-33 improved).
- **Previous iteration:** C-1, C-2, S-1 (A and B), N-2, F-03 and the password field are verified. N-3, N-4, the F-17
  fringes and the live switch remain at severity 1-3.
- **New defects:** N-A (2, = F-18), N-B (3, material and privacy), N-C (2), N-D (1), N-E (2), N-F (1). None is
  severity 4 or more.

ITERATION PASS
