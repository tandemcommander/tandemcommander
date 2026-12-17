# Checker report check_1_a - feature 512, iteration 1, checker A

Material judged: `probe/captures_before/` (original), `probe/captures_before2/` (HEAD0, content and speed
baseline), `probe/captures_after2/` (fixed build `ea5a9ab0`), committed at `4741b2a8`; control runs
`captures_cueh0/`, `captures_cuefx/`, `captures_perfh1|perfh2|perff1|perff2/` used as evidence
(`captures_plh0b`, `captures_plfxb` ignored as instructed). Rules applied word for word:
`review/maintainer-rules-content-first.md` (function first, then speed, then colours).

Method (scratch work in `%TEMP%\c512_1A\`, nothing in the repository but this file):
- my own pair comparison over all 814 id/theme keys of before2 and after2 (`cmp.py`): pixel difference,
  edge density, perf, and the child inventory compared on **class, id, text and rect** of every visible
  child plus the top-level windows (stricter than `gate512.py`, which compares class/id counts and texts
  only);
- a per-control text-pixel inventory (`ctext.py`): for every visible child of the captured window, the
  text-like pixels inside its rectangle (Dark: luminance >= 120, i.e. including #969696 grey text;
  Default: <= 90) before2 vs after2; every control that lost > 15 % was looked at;
- side-by-side images with difference masks for every flagged capture, every Default capture that
  differs, the crops without an inventory origin, and the places of every F-nn; colours sampled with PIL.

---

## Content

**Child inventory: equal in all 787 pairs.** No visible child window is missing, hidden, added, renamed
or moved: class, id, text and rect identical for every visible child of every capture, both themes. The
only inventory differences are top-level `SysShadow` windows that now accompany the owner-drawn Dark
popups of the internal viewer / PE Viewer, File Comparator and Disk Map (a consequence of F-03, not a
loss), and the core *Files > New / View With* popups' `PopupMenuClass` windows present in one run and
not the other (popup timing; the captures themselves are whole - see below).

**Per-control text pixels (Dark).** 114 controls lost > 15 % of their bright pixels. Every one was looked
at; all are colour changes the findings asked for, not content: group boxes containing accent checkbox
glyphs (now #383838 / #969696 / #F0F0F0), the Change Drive Menu chips (#F0F0F0 -> face, F-08), spins
(light -> dark, F-14), date pickers (doubled etched digits -> one flat glyph, F-15), DB Viewer's light
scrollbars and frame (F-26), Disk Map's #99B4D1 path bar (F-27), Registry search's #F0F0F0 status bar
(F-28), Undelete's light scrollbar (F-30), tab strips containing checkboxes, and disabled checkbox labels
(#CCCCCC cores -> #969696, F-10). Every label, button, checkbox, field, list row, tree item, tab and
menu item visible in before2 is visible in after2; checkbox labels are native again and whole (e.g.
*Allow only one instance of Tandem Commander at one time* ends "at one" in
`core-config-general-checkbox-unchecked__dark.png`); the Configuration tree is complete down to
*Unpackers in Unpack Dialog Box*; OK / Cancel / Help present on every page in Dark (before2 Dark of
*Tree View* was the one missing them - a stale frame on HEAD0).

**Menus (no child windows; checked by pixels).** Dark: every item of every captured popup present
(owner-drawn viewer popups are narrower, e.g. `diskmap-menu-options-selected-tooltip-path-format`
246 -> 207 px, `core-viewer-menu-help` 213 -> 175 px - no text cut, shortcut columns whole). Default
first captures caught mid-paint (rows missing at the bottom): `codeview-menu-view(-selected-*)`,
`-sub-color-scheme`, `-sub-encoding`, `mdview-menu-view(-selected-*)`, `-sub-color-scheme`,
`peviewer-menu-view`, `gitclient-menu-file(-selected-recent-repositories)`, `gitclient-menu-repository`,
`gitclient-menu-view`. Rule-3 proof: the `-surface` (window DC) and `-wmprint` captures of each are
pixel-identical to before2 (0 px difference); HEAD0 gives the same partial first capture with the same
edge counts (Code View: `before` 4168 / 5108 / 4065 = after2; MD View: `plh0` 4614 / 5626 / 3995 =
after2; before2 even has `codeview-menu-view-sub-encoding` with 0 edges); the Default path of the
plug-ins' menu code is unchanged (`gcdarkmenu.cpp` diff: Dark owner draw only). A direct HEAD0 control
for the Git Client and PE Viewer ids is missing - I accept them on the two methods plus the sister
popups, but list it as an owed completeness check.

**One content loss not proven to be an artefact - C-1 (below, severity 9 by the rule):**
`core-dlg-autoconfig__default.png` - the Archivers Autoconfiguration dialog's status bar
(`msctls_statusbar32` 1019, rect 8,292,622,315, visible in the inventory) is drawn without its top edge
(#D7D7D7 at y 292) and without its size grip (17 vs 41 grip pixels). Present in `before`, `before2` and
`after1` Default; missing only in after2 Default. No second capture method exists for it (no window-DC
note; the 1 % cross-check cannot trigger on a 1-px line and a grip).

## Speed

Gate (`gate.md`): 88 rows. My verification against the control runs:

1. **The alternating proof is weaker than the fix-log states.** `fixed / HEAD0 = 0.884` compares means,
   dominated by `perfh1`, the slow HEAD0 run (perfh2 / perfh1 = 0.749; before2 / perfh2 = 1.02, so
   before2 and perfh2 are the two "normal" HEAD0 runs). Each perf value is "the median of 2 samples" =
   the **larger** of the two (`FxTakePaint`, `s[s.Count/2]`). Comparing best cases instead - min of the
   three HEAD0 values (before2, perfh1, perfh2) vs min of the three fixed values (after2, perff1,
   perff2) over the 80 windows - gives a median ratio **1.045** (fixed slower), and these windows stay
   above HEAD0 by > 10 % and > 1 ms in **every** run:

   | window (Dark) | HEAD0 before2 / perfh1 / perfh2 ms | fixed after2 / perff1 / perff2 ms | best vs best |
   |---|---|---|---|
   | core-ctx-panel-item | 6.29 / 5.41 / (0.09 junk) | 7.87 / 8.13 / 7.59 | +40 %, +2.2 ms |
   | core-config-unpackers-in-unpack-dialog-box | 13.18 / 23.10 / 10.30 | 15.00 / 16.17 / 12.58 | +22 %, +2.3 ms |
   | core-dlg-pluginsmgr | 12.05 / 23.32 / 12.46 | 19.98 / 19.45 / 13.99 | +16 %, +1.9 ms |
   | core-dlg-changeattr | 10.33 / 18.00 / 9.98 | 18.76 / 13.94 / 11.28 | +13 %, +1.3 ms |
   | core-dlg-usermenu | 11.10 / 15.98 / 11.02 | 12.65 / 15.10 / 12.33 | +12 %, +1.3 ms |
   | core-config-panels-combo-focused | 12.91 / 16.15 / 12.24 | 18.51 / 17.92 / 13.69 | +12 %, +1.5 ms |

   Pages with disabled checkboxes are the pattern: User Menu (13 disabled controls) +9..12 %, Packers +8 %,
   Unpackers +22 %, against +2..7 % on pages without (Security +3 %, Tabs +2 %, General +6 %). Fastest
   HEAD0 runs vs the fastest fixed run (perff2): `core-dlg-pluginsmgr` 12.05 / 12.46 -> 13.99,
   `core-dlg-usermenu` 11.10 / 11.02 -> 12.33 stay above both HEAD0 values. See S-2, S-3.
2. **Windows outside every control run** (no HEAD0 rerun under the same conditions):
   - `ftp-config-0-general` **dark 7.75 -> 61.93 ms (+699 %)** (2 samples; the larger is reported). The
     fix-log and addressed_2 describe the PERF rows as "Dark core windows and Default plug-in windows" and
     do not mention this row at all. See S-1.
   - `gitclient-config-2-page2` dark 8.68 -> 9.98 (+15 %), `gitclient-config-3-page3` dark 8.02 -> 9.29
     (+16 %) - in a phase whose plug-in Dark median ratio is 0.881 (i.e. +30 % relative to the phase).
     Part of S-1.
   - Dark core rows outside the alternating set: `core-main-cmdline-focused` 15.64 -> 25.24 (+61 %),
     `core-main-window` 20.83 -> 26.28 (+26 %), `core-dlg-find-ignore` 4.96 -> 6.06, `core-live-config-to-dark`
     13.84 -> 15.42, `core-menu-files-viewwith` 6.35 -> 7.44, `core-state-checkbox-indeterminate`
     10.26 -> 11.51, `core-state-combo-droplist-rest` 12.43 -> 14.12, `core-state-listbox-selected-focused`
     17.56 -> 19.37: within the core-Dark phase shift (median 1.196) but not proven by a control run.
3. **Default.** Core Default under the same conditions (`cueh0` -> `cuefx`): median 1.001 - accepted;
   the three core Default gate rows (`core-config-general` 14.09 -> 16.89, `-edit-focused`, `-panels-combo-rest`)
   are 14.43 -> 14.77, 14.70 -> 14.61, 12.95 -> 13.20 there. Plug-in Default rows (FTP, Git Client,
   PictView, File Comparator sheets, +15..+61 %, `filecomp-window-surface` +105 %, `core-viewer-window`
   +34 %) shift uniformly (plug-in Default median 1.258, including windows with no changed code) - a phase
   load, but no Default control run exists for plug-ins; owed, non-blocking.

Speed regressions not disproven: S-1, S-2, S-3 (each severity 9 by the maintainer's rule).

## Findings F-01 .. F-35

### F-01 Submenu arrows - DONE
`codeview-menu-view-surface`, `mdview-menu-view-surface`, `gitclient-menu-{file,repository,actions}-surface`
Dark: normal arrow #000000 (1.52:1) -> #F0F0F0 12.08:1, selected #FFFFFF 8.50:1, disabled *Resolve
Conflicts* #969696 4.66:1 (sampled; probe rows MENU-ARROW-* agree, also PictView, DB Viewer, Disk Map,
internal viewer / PE Viewer).

### F-02 Row under the viewers' menu bar - DONE
VIEW-LINE-codeview / -mdview: y50 #2D2D2D x984 in PrintWindow and window DC (before #F0F0F0 x984).

### F-03 Native menu bars of the internal viewer / PE Viewer, File Comparator, Disk Map - DONE (screen)
Bars #2D2D2D (y 30-51 sampled: no light neutral pixels in `core-viewer-window-surface`, `filecomp-window`,
`diskmap-window`), popups #2D2D2D with #F0F0F0 text, #264F78 selection, separator pair, arrows in row
ink; Default restored (Default viewer popups pixel-identical to before2 in their `-surface` captures).
Note (severity 2, non-blocking): the full-content PrintWindow of the internal viewer still shows the
light row (VIEW-LINE-viewer / -peviewer PrintWindow 967 px #F0F0F0, window DC 0) while Code View, MD View,
File Comparator and Disk Map using the same technique are dark in both methods - the reason the viewer
alone differs is not explained.

### F-04 Popup separator - DONE
Code View / MD View / Git Client popups: one row #3A3A3A -> #1A1A1A over #464646 (sampled 9 + 9 px per
separator in the arrow column), as the core's popups.

### F-05 Git Client toggle - DONE
`gitclient-window` *Show Remote Branches*: #264F78 fill -> inside #383838, border #969696, mark #F0F0F0.
(The mark is drawn heavier than the core's - 21 vs 16 mark pixels - cosmetic, not returned.)

### F-06 Native popup frame #A0A0A0 - status inbox confirmed
Still #A0A0A0 on rows 0 / 199, columns 0 / 185 of `codeview-menu-view-surface__dark` (unchanged, as decided).

### F-07 Confirmations tree black strip - DONE
`core-config-confirmations__dark`: checked glyph #383838 / #969696 / #F0F0F0 (16 mark px), unchecked
#383838 / #969696; Find's ignore list (`core-list-find-ignore(-toggled)`) shows real glyphs and the toggle.

### F-08 Drive chips - DONE
Visible strip: on chips #2D2D2D with light letters, off #383838 with grey letters; strip frame #555555.

### F-09 Accent checkboxes - DONE
`core-config-general-checkbox-checked`: #60CDFF 153 px -> 0; inside #383838, border #969696, mark
#F0F0F0; indeterminate bar #F0F0F0; unchecked #242424 / #AAAAAA -> #383838 / #969696. Labels native and
whole (the round-1 cut is gone).

### F-10 Disabled checkbox labels - RETURN (severity 3)
- Where: `core-config-user-menu__dark` (*Submenu*, *Separator*, *Execute through shell*, *Open shell
  window*, *Close shell window*, *Show item in User Menu bar*), `core-state-checkbox-disabled-checked__dark`,
  Packers / Unpackers pages.
- Measured: `ThemeRemapDisabledLabel` maps only the neutral cores #CCCCCC -> #969696 (27 px in the
  *Submenu* label) and leaves the ClearType fringes as Windows drew them: #B4B482 48 px (6.42:1),
  #B4CCCC (8.16:1), #CCB482, #9C672D ... In the *Submenu* label the bright fringes outnumber the #969696
  cores; in the capture the disabled labels read as bright as the enabled *Command:* / *Arguments:*
  labels next to them (3x zoom compared).
- Why wrong: palette 1.1 / 1.3 - disabled text #969696 flat; the 511 rule and 1.5 (date picker) remap
  the fringes too. The disabled state is still not distinguishable.
- Proposal: map every pixel of the label by brightness onto the face -> #969696 ramp (fringes included),
  or draw the disabled label in #969696 without ClearType.

### F-11 List-view checkboxes - DONE (with N-1)
Views, Hot Paths, Icon Overlays, `core-list-import-groups`, `core-list-autoconfig`: light / #005FB8
glyphs -> the dialog checkbox glyph. See N-1 (item shift, opaque cell).

### F-12 Field borders - DONE
Edit rest #555555 / focused #969696 (FIELD-REST, FIELD-FOCUS rows; `core-dlg-createdir` focused combo
#FFFFFF -> #969696 on both rows; `core-dlg-copy` focused combo #969696), combo rest #555555 / focused
#969696, PictView Zoom (ZOOM-COMBO-FOCUS). Disabled edits #2D2D2D / border #464646 / text #969696
(Find > Advanced).

### F-13 List / tree frames - DONE
Configuration tree outer #828790 -> #555555, inner #383838; list boxes (`core-state-listbox-*`), Find
ignore list, Undelete list: L1.

### F-14 Spins - DONE
`core-state-spin-rest`: #FAFAFA / #F0F0F0 / #ABADB3 -> buttons #383838, outline #555555, arrows #F0F0F0;
Appearance *Thumbnails*, Find > Advanced, Change Attributes the same. Hot state NOT DRIVEN (owed).

### F-15 Date / time pickers - DONE
`core-dlg-changeattr`, `core-dlg-find-advanced`: doubled etched digits with #FFE8B9 / #B9E8FF fringes ->
one flat #969696 glyph (disabled pickers), field border rule applied.

### F-16 Group boxes and separators - DONE
GROUP-* rows: #555555 1.85:1 on every listed page; separators (*Change Date and Time*, *Options*) one
L1 line.

### F-17 Disabled combo text - DONE
`core-state-combo-disabled`, Find > Advanced *KB* / *day*: #646464 on #333333 -> face #2D2D2D, border
#464646, text #969696.

### F-18 Push buttons - DONE
Default #FFFFFF / #E5E5E5 -> #969696 (inner #898989), rest #9B9B9B -> #555555, focused non-default
#969696 (`core-state-button*`, `core-dlg-copy`, `ftp-config-0-general`). The dotted focus rectangle now
visible is the session's keyboard-cue state (Default shows it too), not this change.

### F-19 Core owner-drawn buttons - DONE
*Options* ▾ (Copy), *Font* ▸ (Appearance), browse ▸: flat face, L1 outline, no 3D bevel (#3A3A3A /
#464646 pair gone).

### F-20 Sheet tab insets - DONE at 96 DPI (code); 150 % owed to a person
No visible change expected or found at 96 DPI (SHEET-TABS rows); the DPI check is NOT DRIVEN - stays
a line of *Manual checks owed*.

### F-21 limit, F-22 inbox, F-23 inbox, F-24 artefact - statuses confirmed
Edit / list-box selection still #0078D7 (`core-dlg-copy`); tree / list-view selection Windows' (unchanged);
Colors samples unchanged; F-24 unreachable state, as argued.

### F-25 DB Viewer current cell - DONE
#B6BED2 -> #264F78 (cell, *Id* header, row selector), focus frame #969696-family, text light.

### F-26 DB Viewer chrome - DONE
Scrollbars #F0F0F0 -> track #171717 / thumb #464646; grid frame left #1A1A1A, right #464646; the light
band separator left of the toolbar gone.

### F-27 Disk Map path bar - DONE
#99B4D1 -> #264F78, edges #F0F0F0 / #FFFFFF / #A0A0A0 -> #464646 / #1A1A1A / face.

### F-28 Registry search status bar - DONE
#F0F0F0 / #FFFFFF / #A0A0A0 -> face #2D2D2D, edges #3A3A3A / #101010, text light.

### F-29 DB Viewer toolbar glyphs - DONE
Black binoculars -> light grey; other glyphs lifted (427 rule).

### F-30 Undelete scrollbar - DONE
Light horizontal scrollbar -> dark style.

### F-31 Renamer dimmed column - DONE
*New Name* text #6D6D6D (2.27:1) -> #969696 (3.96:1).

### F-32 File Comparator right pane frame - artefact CONFIRMED
Row y 300 / column 700 sampled in both methods and both builds: window DC (`-surface`) right pane left
edge #1A1A1A, right / bottom #464646 on HEAD0 **and** fixed; PrintWindow #A0A0A0 / #FFFFFF on HEAD0
**and** fixed. Two methods + HEAD0 under the same conditions: a PrintWindow artefact.

### F-33 inbox, F-35 next item - confirmed
DB Viewer navy menu icons unchanged; File Comparator config pages 1-2 Dark still NOT DRIVEN.

### F-34 PictView popup rows - artefact CONFIRMED
`pictview-menu-1` / `-3` complete down to *Exit* / *Multipage Images* in before2 and after2 (and before).

---

## Default

No Default change caused by the code found, except the unproven C-1. Classified (118 Default captures
differ from before2): keyboard-cue underlines and focus rectangles (configuration pages, dialogs,
plug-in dialogs - after2 vs `cueh0` HEAD0 under the same conditions: pixel-identical on every
Configuration page except the stale OK / Cancel / Help strip of *Confirmations*, *Tree View*, *Viewers*,
present in one run and missing in the other on both builds); clipboard (*Paste* enabled,
`core-ctx-panel-empty` taller); data (Git Client commit hash and time, Undelete free space, panels'
contents); the internal viewer's caption; native popups caught mid-paint (proven above); HEAD0's own
partial popups (`core-menu-files` before2 lacks *Exit*). `cueh0` vs `cuefx` menus: pixel-identical.

---

## New defects

### S-1 FTP Configuration *General* page in Dark paints 8x slower than HEAD0, unexplained
- Where: `ftp-config-0-general__dark` (perf.tsv line 234 of both runs); also Git Client options pages 2
  and 3 Dark.
- Measured: 7.75 ms (before2) -> **61.93 ms** (after2), +699 %; Git Client page 2 8.68 -> 9.98, page 3
  8.02 -> 9.29. No HEAD0 / fixed control run of plug-in sheets exists (plh0 aborted). The fix-log's
  account of the PERF gate omits this row.
- Why wrong: performance gate - "the Dark paint must be no slower than HEAD0's Dark paint within noise";
  a slow-paint defect is fatal by the maintainer's rule; with 2 samples per value one spike is enough,
  but no measurement shows it is one.
- Severity: 9 (rule: an unproven speed regression blocks the pass).
- Proposal: alternating HEAD0 / fixed / HEAD0 / fixed runs of the plug-in sheets in Dark with >= 10
  synchronous repaints per page (true median); if FTP General stays slow, find the cost (the page has 4
  checkboxes, an edit, the tab strip, 3 push buttons).

### S-2 Dark pages with checkboxes (most with disabled checkboxes) are slower than HEAD0 in every run
- Where: `core-config-unpackers-in-unpack-dialog-box`, `core-dlg-usermenu`, `core-dlg-pluginsmgr`,
  `core-dlg-changeattr`, `core-config-panels-combo-focused` (Dark) - table in *Speed*.
- Measured: best of three fixed runs above best of three HEAD0 runs by +12..+22 % and +1.3..+2.3 ms;
  median best-vs-best over all 80 windows +4.5 %. The coordinator's 0.884 uses means skewed by the slow
  HEAD0 run perfh1.
- Likely cause (code read, `src/themes.cpp` `ThemePaintOptionButton` l. 887-951): every checkbox now
  paints into a fresh `CreateCompatibleDC` + `CreateDIBSection` on every `WM_PAINT` (HEAD0 painted it
  natively), and every disabled checkbox runs the per-pixel `ThemeRemapDisabledLabel` over its whole
  client area, uncached - 113-302 µs per label in the Debug build the probes run (`remapbench`).
  Performance rule 2: "Per-pixel remaps ... of a full control on every WM_PAINT are not acceptable ...
  If a remap is truly unavoidable, limit it to the smallest region, cache the result, and prove with
  measurements that the cost is invisible."
- Severity: 9 (rule).
- Proposal: cache the overlaid bitmap per (state, size, DPI) or draw the disabled label directly in
  #969696 (which also fixes F-10); remap only the label's text rectangle; re-measure alternating with
  >= 10 samples per window and report the true median.

### S-3 The panel context menu paints slower than on HEAD0 although its pixels are identical
- Where: `core-ctx-panel-item__dark` (`PopupMenuClass`, the core's own popup).
- Measured: HEAD0 6.29 / 5.41 ms (third run 0.09 = a closing popup), fixed 7.87 / 8.13 / 7.59 ms -
  every fixed value above every valid HEAD0 value, +21..+50 %, +1.3..+2.7 ms; the after2 capture is
  pixel-identical to before2 (0 px difference). Cause unknown (menu3.cpp is unchanged).
- Severity: 9 (rule).
- Proposal: re-measure alternating with >= 10 samples; if confirmed, profile the popup's paint (icons,
  theme brushes, any new subclass on the popup or its owner).

### C-1 Archivers Autoconfiguration (Default): status bar top edge and size grip not painted
- Where: `core-dlg-autoconfig__default.png` (after2) vs the same id in `before`, `before2`, `after1`.
- Measured: column x 300, y 288-299: HEAD0 / after1 have the status bar's #D7D7D7 top line at y 292,
  after2 has #F0F0F0 only; grip pixels 41 -> 17. The status bar (`msctls_statusbar32` 1019) is visible in
  the inventory with the same rect. No second capture method; no status-bar code changed in the diff.
- Why wrong: maintainer rule 1/3 - partly painted content counts as a regression unless proven an
  artefact (two methods, inventory, HEAD0 under the same conditions). Probably capture timing, but
  unproven.
- Severity: 9 (rule; likely to be cleared by the proof).
- Proposal: re-capture this dialog in Default on HEAD0 and the fixed build back to back with a
  window-DC capture next to the PrintWindow one.

### N-1 Dark list-view checkbox lists: items shifted 3 px right, opaque glyph cell
- Where: `core-config-hot-paths__dark` (also Views, Icon Overlays, import / autoconfig lists).
- Measured: row y 141-154: checkbox 246-258 -> 247-259, icon 265-274 -> 268-277, text from x 280 -> 283
  (Default after2 and HEAD0 Dark: 280). The new 16-px state image (13-px glyph centred) is wider than the
  native one. The 24-bit opaque cell paints #383838 on the hot / selected row's #303030 (a 16x16 square,
  1.1:1, visible at zoom; on a #264F78 selection it would be a dark block).
- Why wrong: Dark and Default lay out the same list differently; names ellipsize 3 px earlier in Dark;
  the opaque cell breaks a row's selection fill.
- Severity: 2 (backlog; non-blocking).
- Proposal: build the Dark image list at the native state-image size (`ImageList_GetIconSize` of the
  list's current state list / `SM_CXMENUCHECK`), and keep the cell transparent or paint it in the row
  colour via custom draw.

---

Summary: content losses - none proven; one unproven Default partial paint (C-1). Speed - S-1 (FTP
General Dark +699 %, Git Client pages 2-3 Dark, no control run), S-2 (checkbox pages +12..+22 % in every
run, per-pixel uncached remap), S-3 (panel context menu +21..+50 %). F-nn with status fix: 25 DONE,
1 RETURN (F-10, severity 3); F-32 and F-34 artefacts confirmed; inbox / limit / next-item statuses
confirmed. Default: no code-caused change found besides C-1. New defects: S-1, S-2, S-3, C-1 (severity
9 by the rules), N-1 (severity 2).

ITERATION RETURN (4 findings of severity 4+)
