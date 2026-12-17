# Checker report check_2_a - feature 512, iteration 2, checker A

Material judged (committed at `0040793f`):
- `probe/captures_before/`: the original assessment, HEAD0.
- `probe/captures_before2/`: HEAD0 again with the improved probes; the content and speed baseline.
- `probe/captures_after5/`: the round 3 build. Its gate is `gate.md`, its logs `result_after5_core.txt` /
  `result_after5_plugins.txt`.
- The control runs in the probe folder: `p5h1` / `p5h2` (aborted) / `p5f1`, `cfh0` / `cffx`, `dp5*`, `lsh0` / `lsfx`,
  `svh*` / `svf*`, `perfh*` / `perff*`, `quick4`.
- `captures_after2` and `captures_after3`, only to locate what each round changed.

Rules applied word for word: `review/maintainer-rules-content-first.md`, in its order: function first, then speed,
then colours. I did not run the program or any probe, and I wrote nothing in the repository except this file. Scratch
work is in `%TEMP%\c512_2A\`.

Re-read before the verdict (19:36): the section *Control runs of the round 3 build* of `addressed_3.md` still holds
`CONTROL-RUNS-PLACEHOLDER`. `fix-log.md` still ends at *Chain H interrupted by the maintainer's own copy (19:17)*
(660 lines). No `pch*` / `pcf*` run exists. Under rules 3 and 8, every item below that waits for those runs counts as
unproven.

How I checked (my own scripts, stricter than `gate512.py`):
- **Inventory.** I compared every row of both inventories, 787 pairs before2 -> after5: child and top-level windows,
  on class, id, visible, text **and rect**. The gate compares only visible children.
- **Per-control ink.** For every visible child of the captured top-level window, I compared the text-like pixels
  inside its rect, inset by 3 px, before2 vs after5:
  - threshold: Dark luminance >= 120 (this includes the #969696 grey text); Default <= 90;
  - measured per control: the count, the first ink column and the last ink column, so that a label cut at its end or
    shifted is found;
  - a control was flagged when it lost more than 15 % of its ink pixels or moved by more than 1 px;
  - every flagged control was looked at.
- **Pixel diffs.** Per-id pixel diffs before2 -> after5, after2 -> after5 and after3 -> after5, with the bounding box
  of every difference larger than 3 units. Every differing Default capture was viewed in a side-by-side crop.
- **New black areas.** A scan for new near-black areas in every Dark capture, looking for the round 3 regression.
- **Live captures.** The `*-live-*` captures compared with `captures_before`. before2 has no live captures, so the
  gate never compared them.
- **Measured spots.** Colours were sampled with PIL and the WCAG contrast computed against #2D2D2D. List-view rows
  were measured by their ink segments.

---

## Content

**Inventory: equal in all 787 pairs.**
- No child window is missing, hidden, added, re-texted or moved (class, id, visible, text and rect identical), in
  either theme.
- Top-level differences, all benign:
  - the `SysShadow` window of the owner-drawn Dark popups: the internal viewer / PE Viewer, File Comparator and Disk
    Map;
  - one extra `PopupMenuClass` + `SysShadow` in `core-menu-files-viewwith(-parent)` Dark, which depends on the moment
    the inventory was written.

**Dark: no content loss found.**
- The per-control ink check flagged only colour changes the findings asked for:
  - the accent checkbox glyph replaced by #383838 / #969696 / #F0F0F0, about 65 px per checked box (F-09);
  - the light list, tree and group frames now #555555 (F-13, F-16);
  - the drive chips (F-08);
  - the disabled-glyph borders now #969696;
  - the date pickers (F-15).
- No checkbox, radio, push-button, static or list label ends earlier than in before2. Every last ink column is
  within 1 px.
- Examples, read in the captures:
  - *Allow only one instance of Tandem Commander at one* ends at "one" as on HEAD0 (`core-config-general__dark`).
  - "FTP connections (bookmarks, proxy servers, server typ…" ellipsizes exactly as HEAD0 Dark
    (`core-dlg-import-groups__dark`).
  - The Configuration tree is complete down to *Unpackers in Unpack Dialog Box*.
  - OK / Cancel / Help are present on every Dark Configuration page.
- The owner-drawn viewer, File Comparator and Disk Map popups are narrower than HEAD0's native ones.
  - Every one of these captures is pixel-identical to after2, where both iteration 1 checkers compared them item by
    item.
  - Every item and shortcut is whole.
- The Renamer preview (`renamer-dlg__dark`) is still filling at the moment of capture: row 3 has no date, time or
  path. The before2 capture of HEAD0 caught the same asynchronous fill earlier, with an empty preview.
  - after5 shows more than its baseline, and the mechanism is shown on HEAD0.
  - after3 has all three rows.
  - Not a loss.

**Live switch (checked against `captures_before`, because before2 has none).**
- `codeview`, `mdview`, `pictview`, `filecomp`, `intviewer`, `findwindow` `-live-0-default` and `-live-2-default`:
  pixel-identical to HEAD0. The switch back leaves nothing changed (G1).
- `gitclient-live-*`: differ only by the commit hash and time.
- `core-live-config-to-dark` / `-start` / `-back`: pixel-identical to before2.
- `-live-1-dark`: complete. The menus are converted and every item is present.

**Default: three places where content is missing in after5, one of them not reported by the run.** See C-1 and C-2
below. All other Default differences were classified as follows (42 of 395 differ, 353 are identical):
- clocks in the time pickers, free space, file dates, Git commit hash and time;
- the caret, one size-grip block, caption activation;
- HEAD0's own partial captures that are whole in after5: `core-menu-files` without *Exit*, the strip of *History*,
  *Language* and *Tree View* in before2;
- submenu arrows of a popup's last item, a timing effect shown on HEAD0 in iteration 1.

Content losses open: **C-1** (Configuration OK / Cancel / Help in Default) and **C-2** (`ftp-dlg-connect` Default),
both severity 9 under the rules until proven.

---

## Speed

PERF rows of the gate (single pass), settled against every run of both builds under comparable conditions. HEAD0
values come from before2, `p5h1`, `p5h2`, `perfh3`, `perfh4`, `cfh0` and `cueh0`. Round 3 values come from after5,
`p5f1`, `cffx` and `quick4`.

| window | gate before2 -> after5 | HEAD0 runs | round 3 runs | verdict |
|---|---|---|---|---|
| `core-config-alternate-viewers` dark | 9.10 -> 10.21 | 9.10 / 9.64 / 9.39 / 10.64 / 9.62 | 10.21 / 9.52 / 9.96 | settled: best 9.10 vs 9.52 (+0.42 ms) |
| `core-config-keyboard` dark | 6.73 -> 7.98 | 6.73 / 7.11 / 7.70 / 16.07 / 8.09 | 7.98 / 7.45 / 7.38 | settled: best +0.65 ms |
| `core-menu-left` dark | 6.16 -> 7.46 | 6.16 / 7.61 / 6.57 / 7.85 / 8.18 | 7.46 / 5.90 | settled |
| `core-menu-help` default | 5.53 -> 7.45 | 5.53 / 7.56 (`cueh0`) | 7.45 / 5.41 / 5.36 / 5.55 | settled: HEAD0 itself reaches 7.56 |
| `core-viewer-window` default | 3.12 -> 4.22 | 3.12 / 4.22 / 3.80 (`svh*`) | 4.22 / 3.24 / 3.63 / 5.36 | settled |
| `core-dlg-changeattr` dark | 10.33 -> 11.76 | 10.33 / 9.95 / (15.67 loaded) / 10.33 / 13.58 | 11.76 / 10.88 / 11.67 | **not settled**, see S-1 |

The window-specific iteration 1 items, re-measured:
- `ftp-config-0-general` Dark: 4.88 ms in after5, 7.75 before2. Settled.
- `core-ctx-panel-item` Dark: HEAD0 6.29 / 7.38, round 3 6.24 / 7.44. Settled.
- `core-main-window` Dark: 20.83 -> 15.82. Settled.
- `core-main-cmdline-focused` Dark: 15.64 -> 16.19, within noise; the round 2 diag `dm*` gives 0.93 / 0.87 ms for the
  child. Settled.
- `core-config-panels-combo-focused` Dark: 12.91 -> 12.62. Settled.
- User Menu / Unpackers pages: round 3 values at HEAD0 level. Settled.

Group medians, after5 / before2:

| | Dark | Default |
|---|---|---|
| core | 0.992 | 0.998 |
| plug-ins | 0.814 | 0.971 |

- `perfcmp512.py p5h1 p5f1 dark`: 1.009 over 92 windows.
- `p5f1` / mean(`p5h1`, `p5h2`) over 78 windows: 0.925.
- `cfh0` / `cffx` Default: 0.931, one pair. In that pair single pages go both ways by up to +95 %. It is too noisy for
  a per-window verdict, but whole-run Default is unchanged.
- `diagcmp512.py dp5h1,dp5h2 dp5f1,dp5f2`:
  - pages: General Dark 0.982, Panels Dark 1.012, Default 0.993 / 0.992;
  - checkboxes per control: 0.77-1.08.
- The `svh*` / `svf*` Default 1.164 (round 2 build, ABBA) is contradicted by after3 and after5: the Default
  `core-state-*` values are back at HEAD0 level, for example `core-state-combo-droplist-rest` 12.38 / 12.09 HEAD0 vs
  12.79 / 12.35. It was load.

Open: **S-1** (Plugins Manager and Change Attributes, Dark). It is unproven because the round 3 control chain was
interrupted: `p5h2` aborted, `p5f2` never ran.

---

## Findings F-01 .. F-35

These captures are pixel-identical between after2 and after5 (0 differences > 3 units), so the iteration 1 sampling
carries over:
- every Code View / MD View / Git Client / PictView / DB Viewer / Disk Map / File Comparator / internal viewer popup;
- `dbviewer-window`, `filecomp-window`, `codeview-window`, `mdview-window`.

The probe rows of after5 were read as well: MENU-ARROW, VIEW-LINE, FIELD, ZOOM, GROUP, SHEET.

### F-01 Submenu arrows - DONE
MENU-ARROW rows of after5 for Code View, MD View, PictView, DB Viewer, Disk Map and the internal viewer / PE Viewer:
- normal arrow #F0F0F0 on #2D2D2D, 12.08:1;
- selected #FFFFFF on #264F78, 8.50:1.

The popups are identical to after2 (Git Client disabled arrow #969696, 4.66:1).

### F-02 Row under the viewers' menu bar - DONE
VIEW-LINE-codeview and VIEW-LINE-mdview: y50 #2D2D2D x984 with both PrintWindow and the window DC (HEAD0: #F0F0F0
x984).

### F-03 Native menu bars / popups of the internal viewer, PE Viewer, File Comparator, Disk Map - DONE
- Bars #2D2D2D; popups #2D2D2D with #F0F0F0 text and #264F78 selection; identical to after2.
- `intviewer-live-1-dark` shows the bar converted on a live switch, and `-live-2-default` is identical to HEAD0.
- The severity 1-2 note stands (see *Iteration 1 items*): the PrintWindow row y50 of the internal viewer / PE Viewer
  is #F0F0F0 x967, while the window DC is clean.

### F-04 Popup separator - DONE
Identical to after2: #1A1A1A over #464646.

### F-05 Git Client toggle - DONE
`gitclient-window__dark` differs from after2 only by the commit hash and time. The toggle is #383838 / #969696 /
#F0F0F0.

### F-06 Native popup frame #A0A0A0 - status inbox confirmed
Unchanged.

### F-07 Confirmations tree strip - DONE
`core-config-confirmations__dark`:
- the HEAD0 black column is gone;
- every row shows its glyph, checked #383838 / #969696 / #F0F0F0, unchecked #383838 / #969696;
- the text starts at the same x as HEAD0.

`core-dlg-find-ignore(-toggled)`: real glyphs, text at x 38 as before2.

### F-08 Drive chips - DONE
Change Drive Menu: the on chips are #2D2D2D with light letters in the visible strip, the separators strip has grey
letters, the strip frame is #555555. The HEAD0 #F0F0F0 chips (4368 px) are gone.

### F-09 Accent checkboxes - DONE
`core-config-general-checkbox-checked`:
- #60CDFF 135 px -> 0;
- inside #383838 105 px, border #969696 48 px (4.66:1), mark #F0F0F0 (12.08:1).

Other states:
- indeterminate: bar #F0F0F0 (`core-state-checkbox-indeterminate`);
- unchecked: #242424 / #AAAAAA -> #383838 / #969696;
- disabled checked: fill #2D2D2D, border and mark #969696, as in palette 1.3.

Applied on every Dark checkbox in the core and plug-in captures I viewed: Checksum, 7-Zip, SFTP, Undelete, FTP,
Renamer, Registry search.

### F-10 Disabled checkbox labels - DONE (iteration 1 RETURN of A sev 3 / B sev 2 fixed)
`core-config-user-menu__dark` (label ink pixels brighter than #969696):

| label | before2 | after2 | after3 / after5 | brightest in after5 |
|---|---|---|---|---|
| *Submenu* | 106 | 85 | **0** | #969696 |
| *Execute through shell* | 250 | 191 | **0** | #969696 |
| *Show item in User Menu bar* | 292 | 236 | **0** | #969696 |

FTP *Save password* (disabled): 0 of 284 brighter, brightest #969696.

### F-11 List-view checkboxes - DONE (iteration 1 RETURN of B sev 9 / N-1 of A fixed)
Ink segments of row 1 in `core-config-hot-paths`:

| build | glyph | icon | text from |
|---|---|---|---|
| before2 Default | 246-258 | 265-274 | 280 |
| after2 Dark | 247-259 | 270-275 | 283 (the shift) |
| after5 Dark | 246-258 | 267-272 | 280, as HEAD0 |

`core-dlg-import-groups`: the text starts at x 25 as before2 Dark and Default. The ellipsis "…server typ…" is
identical to HEAD0 Dark (after2 had "…ty…"). The glyphs are #383838 / #969696 / #F0F0F0.

### F-12 Field borders - DONE
FIELD rows of after5, with PrintWindow and the window DC:

| field | rest ring0 / ring1 | focused ring0 / ring1 |
|---|---|---|
| edit | #555555 / #383838 | #969696 / #383838 |
| combo | #555555 / #333333 | #969696 / #333333 |

ZOOM-COMBO-FOCUS: #555555 -> #969696. The round 3 change (the border alone when its rings cover the edge) shows no
second edge; edits in Configuration, Find, SFTP and the internal viewer page were viewed.

### F-13 List / tree frames - DONE
Configuration tree outer #828790 (1750 px) -> #555555 (1750 px). List boxes and the Find ignore list: L1.

### F-14 Spins - DONE
`core-state-spin-rest`: #FAFAFA / #F0F0F0 / #ABADB3 -> buttons #383838 (348 px), outline #555555, arrows #F0F0F0.
The hot state is NOT DRIVEN (SPIN-HOT row; owed to a person).

### F-15 Date / time pickers - DONE
`core-dlg-changeattr__dark`, `core-dlg-find-advanced__dark`: the doubled, fringed digits became one flat grey glyph,
and the picker border follows the field rule.

### F-16 Group boxes / separators - DONE
GROUP rows: #555555, 1.85:1, on every listed page. `core-config-recycle-bin-groupbox`: #101010 -> #555555.

### F-17 Disabled combo text - DONE
`core-state-combo-disabled`: face #333333 -> #2D2D2D, border #464646, arrow #969696.

Note, severity 1, not returned: the text is ClearType. Its most frequent ink is the remapped fringe #868664 (68 px,
3.68:1); the neutral #969696 has 21 px. It reads grey, but it is not "flat" as F-10 now is. Inbox at the close.

### F-18 Push buttons - DONE
`core-state-button-*`:
- default ring #969696 / #898989;
- focused non-default #969696;
- default while another is focused #555555 / #4F4F4F.

Identical to after2 apart from the session's dotted focus rectangle, which differs the same way in Default (84 px).
For the round 3 regression check see *New defects* (all clear).

### F-19 Core owner-drawn buttons - DONE
Appearance *Font ▸*, Copy *Options ▾*, the browse ▸ buttons: flat, L1 outline (viewed; unchanged since after2 except
ClearType rounding of ≤ 3 units).

### F-20 Sheet tab insets - DONE at 96 DPI
SHEET rows; the tab strips are unchanged at 96 DPI. 150 % is owed to a person (*Manual checks owed*).

### F-21 limit, F-22 inbox, F-23 inbox - statuses confirmed
Unchanged: #0078D7 text selection, Windows' list and tree selection, Colors samples.

### F-24 artefact - confirmed
`core-live-config-to-dark__dark` after5 is pixel-identical to before2 (0 px).

### F-25 DB Viewer current cell - DONE
#264F78 cell, *Id* header and row selector; `dbviewer-window` identical to after2.

### F-26 DB Viewer chrome - DONE
Dark scrollbars (track #171717), grid frame and band separator; identical to after2.

### F-27 Disk Map path bar - DONE
#264F78 bar; after5 differs from after2 only by the timing values in the bar text (data).

### F-28 Registry search status bar - DONE
`regedt-dlg-find__dark`: face status bar, light text.

### F-29 DB Viewer toolbar glyphs - DONE
Identical to after2: light binoculars.

### F-30 Undelete scrollbar - DONE
The horizontal scrollbar is dark. `undelete-dlg-restore` differs from after2 only by the free space.

### F-31 Renamer dimmed column - DONE
*New Name* #969696 on the list.

### F-32 File Comparator right pane frame - artefact confirmed
`filecomp-window__dark` is identical to after2. Iteration 1's two-method + HEAD0 proof stands.

### F-33 inbox - confirmed
`dbviewer-menu-3` is identical to after2.

### F-34 PictView popup rows - artefact confirmed
`pictview-menu-1` / `-3` are identical to after2 and complete down to *Exit*.

### F-35 next item - confirmed
File Comparator configuration pages 1-2 in Dark were not judged.

### Iteration 1 items (both checkers), re-verified

| item | verdict | evidence |
|---|---|---|
| A S-1 / B S-1 `ftp-config-0-general` Dark x8 | DONE | 4.88 ms in after5; round 2 alternation 6.70 / 7.00 vs 5.51 / 7.33 |
| A S-2 checkbox pages slower | partly DONE | General, Panels, User Menu, Unpackers, Panels combo: at HEAD0 level in after5 / `p5f1` / `quick4`; `dp5` per control 0.93-0.96. **Plugins Manager and Change Attributes remain** -> S-1 below |
| A S-3 `core-ctx-panel-item` | DONE | HEAD0 6.29 / 7.38, round 3 6.24 / 7.44 |
| A C-1 / B C-2 Autoconfiguration status bar (Default) | DONE | `core-dlg-autoconfig__default` after5 pixel-identical to before2; `lsh0` / `lsfx` all 9 identical |
| A N-1 / B C-1 / F-11 list-view shift | DONE | see F-11 |
| A F-10 / B F-10 | DONE | see F-10 |
| B S-1, the other 34 windows without a control | DONE except S-1 | main window, states, viewer, plug-in Default pages: after5 at HEAD0 level; chain E `pdh*` / `pdf*` Default plug-ins 1.004 |
| B N-1 live switch not captured | DONE | after5 holds the live section; compared with `captures_before` (see *Content*). The gate cannot compare it, because before2 has no live captures |
| B N-2 probe / gate blind to a missing button strip | **RETURN (severity 4)** | see N-2 below |
| B N-3 viewer light row (PrintWindow only) | still present, severity 1-2, Inbox | VIEW-LINE-viewer / -peviewer PrintWindow 967 px #F0F0F0, window DC 0. `intviewer-live-1-dark` shows a 17-px #F0F0F0 piece at y50 above the scrollbar |
| B N-4 disabled time picker spin keeps the enabled look | still present, severity 1, Inbox | `core-dlg-changeattr__dark` |

---

## Default

No Default drawing change was found that the code causes. Classification of the 42 differing Default captures is in
*Content*.

The probe's own DEFAULT-SAME rows agree. They also flag `core-config-viewers__default.png: 4611 pixels differ from
before2`; that capture is C-1, and the run did not report it.

The Default speed is unchanged:
- whole-run after5 / before2: 0.994;
- `dp5` Default pages: 0.993 / 0.992;
- `core-menu-help` and `core-viewer-window`: settled by HEAD0's own spread.

Open in Default: C-1 and C-2, both unproven content losses. Default is therefore not yet proven unchanged (G1).

---

## New defects

### C-1 Configuration in Default: OK / Cancel / Help not painted in the fixed build's full runs, both capture methods agree - unexplained
- Where:
  - `captures_after5/core-config-viewers__default.png`: no OK, Cancel or Help. The same in after2 and after3.
  - `captures_after5/core-config-external-archivers-locations__default.png`: Cancel and Help missing, OK present.
    after3 has no buttons.
  - Strip rect 446-685 x 712-735.
- Measured: dark text pixels in the strip, per run.

  | page | before | before2 | after1 | after2 | after3 | after5 | cueh0 | cuefx | cfh0 | cffx |
  |---|---|---|---|---|---|---|---|---|---|---|
  | Viewers | 241 | 241 | 241 | **0** | **0** | **0** | 241 | 241 | 241 | 241 |
  | Ext. Archivers Locations | 241 | 241 | 241 | 241 | **0** | **100** | 241 | 241 | 241 | 241 |

  - The inventory is identical: the three buttons are visible with the same rects.
  - The rest of the page is identical to before2.
- Why this is not proven to be an artefact (rule 3):
  - HEAD0 also misses the strip in single captures (before: General, Colors, Command Shell; before2: History, Language,
    Tree View; cueh0: Confirmations, Tree View). The mechanism exists on both builds.
  - But the after3 / after5 probe takes the window DC "whenever it differs and holds more content". These captures
    carry **no** window-DC note, so at the moment of capture the window DC lacked the buttons as well. The two methods
    agree that the strip was not painted, after a synchronous `RDW_UPDATENOW | RDW_ALLCHILDREN` repaint (FxMeasure)
    just before.
  - In before2 (HEAD0, full run) the same Viewers page had the strip in the window DC (note "PrintWindow differed in
    1249 … px").
  - Viewers is missing in 3 of 3 full runs of the fixed builds and 0 of 2 HEAD0 full runs.
  - The back-to-back control `cfh0` / `cffx` (`-Only config`) shows both builds whole. That proves the fixed build
    can paint the strip in that run mode, not why it is missing in full-run conditions with both methods.
  - `addressed_3.md` settles External Archivers Locations only with `cfh0` / `cffx`, and does not mention Viewers at
    all: it swept after3 -> after5, where Viewers was already missing.
- Severity: 9 (rules 1-3: partly painted content counts as a regression unless proven).
- Proposal:
  - Capture these two pages in Default in the **full-run** order (main, menus, config), HEAD0 and fixed alternating
    (ABAB), with the window DC saved next to the PrintWindow capture.
  - If the fixed build misses the strip again with both methods, find the cause in the Default path. Rounds 2 and 3
    claim no Default change except the list-view image regeneration.
  - Add the strip text count to the gate (see N-2).

### C-2 `ftp-dlg-connect` Default: the lower half not painted, no proof yet
- Where: `captures_after5/ftp-dlg-connect__default.png`.
- Measured:
  - BLANK gate: edges 16032 -> 9274 (0.58).
  - Missing: the Password field and *Save password*, *Advanced…* and its field, and New / Connect / Close / Cancel /
    Help. The per-control ink of these controls dropped to 0.
  - The inventory is identical to before2.
  - No window-DC note, so both methods agreed.
- History: whole in before, before2, `plh0b` (HEAD0), and in after2, after3, `plfxb` (fixed builds). Partial only in
  after5.
- The proof `addressed_3.md` announces (control runs `pch*` / `pcf*`) does not exist at 19:36. Under rules 3 and 8
  this is unproven.
- Severity: 9 (rule; likely cleared by the announced back-to-back control).
- Proposal: run the announced back-to-back HEAD0 / fixed control of this dialog in Default (window DC saved as well),
  and compare the lower half.

### S-1 Plugins Manager and Change Attributes in Dark: the round 3 build stays above HEAD0, not settled
- Where: `core-dlg-pluginsmgr__dark`, `core-dlg-changeattr__dark`.
- Measured (ms; the median of the probe's samples per run):

  | window | HEAD0 runs | HEAD0 median / min | round 3 runs | round 3 median / min | same-conditions pair `p5h1` -> `p5f1` |
  |---|---|---|---|---|---|
  | Plugins Manager | before2 12.05, `p5h1` 12.73, `perfh3` 13.68, `perfh4` 13.54 (loaded runs `p5h2` 20.17, `perfh1` 23.32 left out) | 13.1 / 12.05 | after5 13.16, `p5f1` 15.30, `quick4` 15.97 | 15.30 / 13.16 | 12.73 -> 15.30 (**+20 %, +2.6 ms**) |
  | Change Attributes | 10.33, 9.95, 10.33, (13.58) | 10.33 / 9.95 | 11.76, 10.88, 11.67 | 11.67 / 10.88 | after5 / before2 is the gate row: +14 %, +1.4 ms |

  - Plugins Manager: no fixed run of any round (7 runs) reaches HEAD0's typical 12.0-12.7; best vs best is +9.2 % /
    +1.1 ms.
  - Change Attributes: best vs best is +9.3 % / +0.93 ms.
  - Both dialogs carry checkboxes the `dp5` per-control proof does not cover: tri-state, and disabled (the remap
    path). Change Attributes also has disabled pickers and spins; Plugins Manager has a disabled checkbox 450 px wide.
  - The round 3 alternating chain that should settle them was interrupted: `p5h2` aborted under load (`p5h2` /
    `p5h1` 1.16), `p5f2` never ran.
- Why wrong: performance gate. Under the same conditions the only complete pair exceeds +10 % and 1 ms for Plugins
  Manager, and Change Attributes exceeds it in the gate. Missing proof counts as unproven (rule 8).
- Severity: 9 (rule: an unproven speed regression blocks).
- Proposal:
  - Finish the ABAB chain.
  - Run `diag512_paint.ps1 -Detail` on these two dialogs (≥ 10 repaints, per control), so that the disabled and
    tri-state checkbox paths are measured against HEAD0.
  - If the disabled-label remap is the cost, cache it per (size, text, state) or draw the label directly in #969696.

### N-2 (iteration 1 B, returned) The gate still cannot see a missing button strip
- Where: `captures_after5/gate.md`. BLANK, INVENTORY, PERF and MISSING have no row for C-1, while the probe's own
  DEFAULT-SAME row reports 4611 px for the Viewers page.
- What:
  - The probe fix (the window DC when it holds more) helps only when the window DC has the content.
  - The gate's INVENTORY compares rectangles, not paint.
  - The proposed per-control ink check was not added.
  - Consequence in this iteration: a content-loss candidate went unreported in `addressed_3.md`, which swept after3
    -> after5 instead of before2 -> after5.
- Severity: 4 (tooling; it let a severity 9 candidate through).
- Proposal: add a per-control ink gate to `gate512.py`, the one used here:
  - for each visible child of the captured top-level window (rect inset by 3 px), the count, first and last column of
    text pixels, compared with the baseline;
  - flag a loss > 15 % or a last column earlier by > 1 px;
  - in Default, flag any change.
  - Sweep before2 -> after, not the previous after.

### Round 3 regression (shifted / black push buttons, cut checkbox labels): verified gone - no finding
- No new near-black area in any of the 392 Dark captures: pixels with max channel < 12, inside an 8-px inset,
  before2 vs after5; 0 captures gained > 50 px.
- The per-control check finds no Button label whose last ink column moved left. This covers push buttons, enabled /
  disabled / tri-state checkboxes and radios, in every core and plug-in capture with an inventory owner. Examples:
  - *Save configuration on exit* is whole;
  - Configuration OK / Cancel / Help are whole in Dark;
  - Select dialog, FTP, SFTP, Checksum, Undelete, 7-Zip, Registry search, Renamer and the Plugins Manager's disabled
    *Show FS item…* label are whole.
- after3 (round 2, before the regression) -> after5: the 59 Dark captures that differ do so by ≤ 3 units per channel
  (ClearType rounding); the 20 larger differences are clocks, carets, data and captions.

### Observation outside the regression count (pre-existing on HEAD0, missed by the review): a disabled password field shows its text in Dark
- Where: `ftp-dlg-connect__dark` *Password* (Edit 568, disabled while *Anonymous login* is on). It shows
  "anonymous@example.com" in plain text. Default shows bullets (●●●…). This is the same in `captures_before` and
  `captures_before2` (HEAD0).
- Likely cause: the Dark disabled-edit paint draws the window text itself and ignores `ES_PASSWORD`.
- The value here is the anonymous e-mail, which FTP's General page shows in plain text anyway, so the impact here is
  an inconsistency.
- Severity: 3, unsure; it would be higher if any disabled password field can hold a real password. Not caused by 512.
- Proposal: an Inbox item (`measure:512`): check every `ES_PASSWORD` edit in Dark when disabled, and draw it masked
  (or natively).

### Severity 1-3 to the Inbox (non-blocking)
- F-03 / N-3: the internal viewer's PrintWindow-only light row (1-2).
- N-4: the disabled time picker's spin (1).
- F-17 note: disabled combo text has ClearType fringes (1).
- The password observation above (3).

---

Summary:
- Content losses: Dark none. Default has two unproven ones:
  - C-1: OK / Cancel / Help not painted on Viewers and External Archivers Locations in the fixed build's full runs,
    with both capture methods; Viewers was not reported by the run.
  - C-2: `ftp-dlg-connect` lower half, control run pending.
- Speed: S-1, Plugins Manager (+20 % / +2.6 ms in the only complete same-conditions pair) and Change Attributes
  (+14 % in the gate) in Dark, not settled because the round 3 chain was interrupted. Every other PERF row and every
  iteration 1 speed item is settled.
- F-nn:
  - DONE 26: F-01 .. F-05, F-07 .. F-20, F-25 .. F-31. This includes the two iteration 1 returns, F-10 and F-11.
  - Statuses confirmed 9: F-06, F-21, F-22, F-23, F-24, F-32, F-33, F-34, F-35.
  - No F-nn returned.
- Iteration 1 items: all DONE, except S-2 (partly: S-1 here) and N-2 (returned, severity 4).
- Default: unchanged where proven; C-1 and C-2 open.
- New defects:
  - severity 4+: C-1 (9), C-2 (9), S-1 (9), N-2 (4);
  - severity 1-3: four items for the Inbox;
  - the round 3 regression is verified gone.

ITERATION RETURN (4 findings of severity 4+)
