# Fix log - 512-dark-program-wide

Backlog item `dark-theme-code-view-md-view-chrome-and-program-wide-review`. HEAD0 `a3e853aa` (main).

## Measurement before (step 3)

- HEAD0 differs from the maintainer's screenshot tree `b97edcc8` only in backlog files
  (`git diff --stat b97edcc8 a3e853aa`: `backlog/` only), so the two attachments are a real-desktop
  reproduction at HEAD: `codeview_2.png` (black submenu arrows of *Barevné schéma* / *Kódování* on
  `#2D2D2D`), `mdview_1.png` (a light 1 px row under the menu bar across the window).
- Code reading at HEAD0:
  - `src/plugins/codeview/darkmenu.cpp` and `src/plugins/mdview/darkmenu.cpp` (byte-identical) and
    `src/plugins/gitclient/gcdarkmenu.cpp`: `DarkMenuDrawItem` / `GcDarkMenuDrawItem` draw the
    label, accelerator and check glyph; nothing draws a submenu arrow, so the system draws its own
    (black) after `WM_DRAWITEM`.
  - Git Client paints over the light row under its owner-drawn menu bar
    (`CGcFrame::PaintMenuBarLine`, `gcframe.cpp`, after `WM_NCPAINT` / `WM_NCACTIVATE`); Code View
    (`viewer.cpp`) and MD View (`viewer.cpp`) have no such handler.
  - `src/themes.cpp` `ThemeApplyChildEnumProc`: radio buttons and group boxes get classic drawing
    plus the dark subclasses `ThemeRadioGlyphSubclassProc` (grey ring `COLOR_GRAYTEXT`, inside
    `COLOR_WINDOW`, dot `COLOR_BTNTEXT`) / `ThemeGroupBoxSubclassProc` (`EDGE_ETCHED` in the Dark 3D
    pair: `#101010` line on `#2D2D2D`, 1.3:1 per 511's verification); every other `Button`
    (checkboxes, push buttons) gets the system's `DarkMode_Explorer` style - its checked checkbox is
    filled with the user's accent colour. Edits (no own scrollbars) and combo boxes get
    `DarkMode_CFD`, whose focused border is drawn by the system.
- The full before material (the whole program, Dark and Default) is captured in the material phase
  below (maintainer decision 1a).

## The system (maintainer decision 1, written before any fix)

Roles are separate `general-purpose` agents; each gets only its brief and the files it names.

1. **(a) Material - agents M1 (core) and M2 (plug-ins).** Each writes one probe
   (`probe/dark512_core.ps1`, `probe/dark512_plugins.ps1`, contract `contracts/material.md`) that
   captures its part of the catalogue below in Dark and Default, with `index.tsv` naming every
   capture, and measures the rows of `quickstart.md` that fall in its part. The run executes the
   probes with label `before` on the HEAD0 build, later `after1`, `after2`, ... on the merged
   branch. One probe at a time: mutex `Local\Tandem512Probe`, registry backup / restore / verify,
   abort without touching the key when a foreign `tandemcommander.exe` appears.
2. **(b) UI review - agents R-A, R-B, R-C**, independent, at the same time. Each gets the before
   captures and their index, the Dark palette (`src/common/themes_palette.h`), the maintainer's
   report and two screenshots, and the three related 511 items. Each names every defect it sees
   (where, what, measured colour, why wrong, severity, proposal; contract `contracts/findings.md`)
   into `review/reviewer_<A|B|C>.md`. None sees another's report.
3. **(c) Coordinator - agent C1.** Gets the three reports, the captures, the palette and the code
   sites; writes `review/consolidated.md`: the palette table (one rule per control kind and state),
   the findings `F-nn` (merged, severity, status fix / limit / inbox / next item, package), the
   disagreements and how they were decided, the related items. The palette table is copied below.
   The coordinator is asked again whenever a fix would need a new rule (consistency guard).
4. **(d) Implementation - agents I1 (the plug-ins' own dark menus and viewer chrome: Code View, MD
   View, Git Client), I2 (the core's control theming in `src/themes.cpp` + the pure rules
   `src/common/themes_controls.h` with saltests), I3 (plug-in specific findings, only if any).**
   Each works in its own git worktree with its own build folder, follows only the palette table,
   commits there and reports per `F-nn`. The run merges their commits, builds `full`, runs saltests
   and both probes (`after<n>`), and writes `review/addressed_<n>.md`.
5. **(e) UI check - two fresh agents per iteration (V-x, V-y)**, each given the original before
   captures, `review/consolidated.md`, the after captures and `review/addressed_<n>.md`; each
   returns per `F-nn` DONE or RETURN and names new defects (`review/check_<n>_<x|y>.md`). Every
   RETURN of severity 4+ is fixed (by the I agent of its package or the run), then a new iteration
   with fresh checkers. End: at least two iterations and an iteration without a RETURN of severity
   4+; severity 1-3 leftovers become Inbox items.
6. Then the run's own step-7 refute-first review (separate from the checkers).

## Material catalogue (FR-013, before the first capture)

Both themes for every entry (Dark is the subject, Default the control). Control states where the
window shows them: a checked and an unchecked checkbox, a disabled control, a focused edit and a
focused combo box, a selected list row, a hot (hovered) item where a probe can drive it.

**Core (M1)**
- main window: panels, the menu bar, the top rebar (toolbar, drive bar), the command line focused,
  the status / information line; both panels with a selection;
- every popup of the main menu bar, with a submenu opened where there is one (e.g. *View > Sort*);
  the panels' context menu; the drive menu; a menu with a disabled item;
- *Configuration*: every page of the tree (each page a capture; one page with a focused edit, one
  with a focused combo box, one with a checked and an unchecked checkbox, one with a group box);
- the core's dialogs reachable by one command: Copy, Move, Delete (confirmation), Create
  directory, Change Directory, Find (with its options), Change Attributes, Pack, Unpack, Compare
  directories, Select / Unselect (mask), Plugins Manager, Hot paths (*Configuration* page or
  dialog), User menu editor, Calculate occupied space, Properties of the program's *About*;
  any confirmation box (a message box);
- a live switch Default -> Dark -> Default with *Configuration* open (where drivable).

**Plug-ins (M2)** - every plug-in `on` in `plugins.cfg` (7zip, checksum, codeview, dbviewer,
diskmap, filecomp, folders, gitclient, ftp, mdview, peviewer, pictview, portables, regedt, renamer,
sftp, tar, uncab, undelete, uniso, zip):
- the viewers' windows with a file: Code View, MD View (with the menu-bar row measured), PictView,
  DB Viewer, PE Viewer, File Comparator (two files), Disk Map, Registry Editor, Git Client (a
  fixture repository), Renamer, Checksum (calculate / verify dialog);
- every menu-bar popup of the windows that have one, with every submenu (Code View *View > Colour
  scheme / Encoding*, MD View, Git Client, PictView, File Comparator, Registry Editor, DB Viewer,
  PE Viewer), measured: the submenu arrow colour;
- each plug-in's configuration dialog or sheet with every page (from the Plugins Manager >
  Configure), and its main dialogs that one command opens (FTP / SFTP connect, Undelete's restore,
  ZIP / 7-Zip pack options, Folders, Portables, UnISO / UnCAB / TAR where they have a dialog);
- File Comparator's *Colors* page: captured if it returns, else NOT DRIVEN (the next item's
  repaint block, maintainer decision 4).

NOT DRIVEN entries are listed below with the reason after the before run.

## Build of HEAD0 (T002)

`.\build.cmd full` at `a3e853aa` (branch 512 holds only specs at this point): `BUILD SUCCEEDED`,
21 plug-ins in `plugins.ver`, 198 language modules. A runtime copy without intermediates is kept in
`%TEMP%\tc512_before_build\Debug_x64` (72 MB) for later before re-captures; the material runs use
`build\` itself (the plug-in registration in the registry names the build's path).

## Material - the before run (T003-T005, agents M1 and M2)

Probes `probe/dark512_core.ps1` (M1) and `probe/dark512_plugins.ps1` (M2), label `before`, HEAD0
build, hidden desktop, mutex `Local\Tandem512Probe`; registry key restored and verified identical
(same SHA-256) after each run. `captures_before/`: 345 Dark + 346 Default captures,
`index.tsv` = header + `index_core.tsv` (217) + `index_plugins.tsv` (474). Logs
`result_before_core.txt`, `result_before_plugins.txt`.

- Core: main window, 8 main-menu popups + 14 submenus, disabled items, panel context menus, drive
  menu, all 30 *Configuration* pages, control-state crops, 16 dialogs, Find with its menus, a live
  switch with *Configuration* open. Nothing NOT DRIVEN.
- Plug-ins: windows, every menu-bar popup and submenu, configuration dialogs / sheets with every
  page, the connect / restore / verify / calculate / compare / zoom dialogs of the 21 shipped
  plug-ins.
- NOT DRIVEN (both themes unless said): File Comparator configuration pages 1 (*Colors*) and 2 in
  Dark (the repaint block of the next item, Next #2; both captured in Default); the *Configure*
  button is disabled for Disk Map, Folders, Portables and TAR (no configuration dialog); Git Client
  *Actions > Resolve Conflicts* submenu (the item is disabled; its row is in the popup capture).
- Capture notes for reviewers: native owner-drawn popups in Dark are complete only in the window-DC
  (`-surface`) and `WM_PRINT` (`-wmprint`) captures - PrintWindow shows two or three rows; the
  Code View / MD View text areas show the colour scheme of the maintainer's configuration.

Measured before (Dark / Default):

| Row | Dark | Default |
|---|---|---|
| VIEW-LINE codeview / mdview | 984 light px, row `#F0F0F0` | same |
| VIEW-LINE gitclient | 0 (`#2D2D2D`) | 1084 |
| VIEW-LINE peviewer / filecomp / diskmap (native light menu bars) | 967 / 984 / 984 | same |
| MENU-ARROW Code View, MD View, Git Client (unselected row) | `#000000` on `#2D2D2D`, 1.52:1 | `#282828` on `#F9F9F9`, 14:1 |
| CHECK, checked checkbox (16 Configuration pages) | 167-175 accent px per box | 171-179 |
| FIELD edit rest / focused | `#9B9B9B` / `#FFFFFF` | `#838383` / accent `#0067C0` |
| FIELD combo rest / focused | `#9B9B9B` / unchanged | `#D2D2D2` / unchanged |
| ZOOM-COMBO-FOCUS (PictView) | `#9B9B9B` / `#FFFFFF` | `#8D8D8D` / `#0078D4` |
| GROUP (14 Configuration pages) | `#101010` on `#2D2D2D`, 1.38:1 | `#DCDCDC` on `#F0F0F0`, 1.20:1 |
| SHEET-TABS ftp / pictview / filecomp | `#2D2D2D` | `#F0F0F0` / `#F3F3F3` / `#F0F0F0` |
| LIVE switch with Configuration open | Default->Dark: tree and frame stay light | Dark->Default: clean |

**Incident in a material test run (M1, label try3core)**: the probe's Delete step really deleted
its own fixture folder `%TEMP%\tc512probe\left` (8 items) to the Recycle Bin without a question -
the program's *Use Recycle Bin* option with the shell's own confirmation off. Only the probe's
fixture was touched; the agent removed exactly those 8 items from the Recycle Bin. The probe now
sets *Use Recycle Bin* = 0 and the delete confirmation on in the backed-up key, checks both before
driving Delete, deletes nothing (Delete runs last on `archive.zip` only and is answered *No*) and
logs that the fixture is intact.

## UI review and consolidation (T006-T007, agents R-A, R-B, R-C, C1)

- Three independent reviewers on the before material: `review/reviewer_A.md` (23 findings),
  `reviewer_B.md` (22), `reviewer_C.md` (28). All three found, each on its own: the black checkbox
  strip of *Configuration > Confirmations* (severity 5), the unreadable drive chips of *Change
  Drive Menu and Drive Bar* (4-5), the maintainer's four points, the accent checkboxes, the white
  focus border, the light list frames, DB Viewer's unreadable current cell.
- Coordinator C1: `review/consolidated.md` - 73 reviewer findings merged into 35 (`F-01..F-35`):
  27 `fix`, 4 `inbox` (F-06, F-22, F-23, F-33), 1 `limit` (F-21: the text selection inside edits /
  list boxes is drawn by Windows with the system highlight), 2 `artefact` (F-24 live switch with the
  modal Configuration - unreachable by a user; F-34 PictView popup rows, provisional), 1 `next
  item` (F-35 File Comparator *Colors*). Root causes read in the code (to be confirmed on the build,
  guard G11): F-07 `CreateCheckboxImagelist` Dark path adds a bitmap still selected in a DC; F-11
  dialogs themed before their own `WM_INITDIALOG` sets `LVS_EX_CHECKBOXES`; F-08 a real light
  brush `(HBRUSH)(COLOR_3DFACE + 1)` in `dialogs5.cpp`.

### Palette table (FR-006; the full table with contrasts and sites: `review/consolidated.md` §1)

| Kind | Dark rule |
|---|---|
| Structure line (group box frame, dialog separator, field / list rest border, push-button rest ring) | L1 = `COLOR_WINDOWFRAME` #555555, 1 px |
| Focus / emphasis line (focused field, focused or default push button) | L2 = `COLOR_GRAYTEXT` #969696, 1 px |
| Disabled field / button border | `COLOR_BTNHIGHLIGHT` #464646 |
| Checkbox (radio family) | inside `COLOR_WINDOW` #383838, border #969696, mark / dash `COLOR_BTNTEXT` #F0F0F0; disabled: inside face, mark #969696, label flat #969696; no hot look; list-view / tree checkboxes the same glyph |
| Radio (049, unchanged) | ring #969696, inside #383838, dot #F0F0F0 |
| Text box / combo | fill as Windows draws (edit / editable combo #383838, drop-list #333333), border L1 / L2 on focus (also a drop-list); disabled face fill, #464646 border, text #969696 flat |
| List box / list view / tree in a dialog | client edge = outer L1 + inner `COLOR_WINDOW` (no white line) |
| Selection target | `COLOR_HIGHLIGHT` #264F78 / `COLOR_HIGHLIGHTTEXT`; unfocused #464646 / #F0F0F0 (edits / list boxes: limit F-21; list views / trees: Inbox F-22) |
| Spin | buttons #383838, outline L1, arrows #F0F0F0 (disabled #969696), hot #464646 |
| Date / time picker | grayscale remap keeping only the real highlight block; disabled through the 511 etch rule |
| Core owner-drawn buttons (`CButton`) | flat: face, L1, L2 when focused / default, pressed face #3A3A3A |
| Sheet tab strip (511) | colours unchanged; insets scaled by DPI |
| Content view frame (viewer panes, grids) | sunken pair #1A1A1A / #464646 |
| Status bar | 044 look (also Registry Editor's own `CStatusBar`) |
| Menu bar, the row under a menu bar | `COLOR_MENUBAR`; the 1-px row under a menu bar painted `COLOR_MENUBAR` (Git Client's rule) |
| Popup separator | `COLOR_BTNSHADOW` #1A1A1A over `COLOR_BTNHIGHLIGHT` #464646 (the core's; viewers change to it) |
| Submenu arrow | the row's text ink: #F0F0F0, selected #FFFFFF, disabled #969696; system arrow clipped |
| Grid current cell (DB Viewer) | the selection rule, focus frame #969696 |

Guards G1-G12 (`consolidated.md` §6): Default untouched; no colour outside the table; one look per
control kind; never the system accent in a program-drawn pixel; pure rules in
`src/common/themes_controls.h` / `themes_menu.h` with saltests; DPI-scaled; keyboard cues; leave
push-like / owner-drawn / system dialogs alone; never hide chrome; no repaint loops or GDI leaks;
measure before fixing; one owner per file.

### The run's decisions on C1's open points

- **R1** (F-03): the white native menu bars of the core's internal viewer (also PE Viewer's
  window), File Comparator and Disk Map are created by the program and can take the existing
  owner-drawn dark menu technique (documented APIs) - **fixed in this feature** (package I1). The
  spec clarification on native menus meant menus Windows owns (system menus, shell items); it is
  sharpened accordingly. Reason: item *Expected* "no light lines in any window's chrome ... every
  other plug-in window with a menu bar", severity 3 (rule 11: <= 5 fixed here).
- **R2** (F-18): accepted - the push-button rest ring takes L1 #555555 like fields and lists (one
  line family; the coordinator's consistency guard G3).
- **R3** (F-16): accepted - the dialog separators of 511 change to L1 with the group boxes (FR-005).
- **R4**: the Inbox items F-06, F-22, F-23, F-33 are added at closing (`review:512`); the
  *Zrušit* / *Nápověda* leftover already has the Inbox item
  `plug-in-property-sheets-show-cancel-and-help-in-the-system` (511) - not duplicated.
- **R5**: the material agents extend their probes for the gaps M-1..M-11 and capture the new
  entries' before images now, on the HEAD0 build still in `build\` (the implementation agents
  build in their own worktrees, so `build\` stays HEAD0 until the merge).

## Material follow-up (R5; M1 and M2, before the merge, on the HEAD0 build)

- M1 (`result_before_core_followup.txt`): new sections `viewer`, `lists`, `states`, `dpi` (+ the
  `-Only` sections `filesnew`, `usermenudlg`): the core's internal viewer with every native popup
  (`-surface` / `-wmprint`), Find's *Ignore* list, the settings import list, the archiver
  auto-configuration list, control-state crops (focused / disabled-checked / indeterminate
  checkbox, default / focused push buttons, drop-list and disabled combo, list box selected
  focused / unfocused, edit with selected text, spin); *Files > New* and the *User menu* dialog
  recaptured. Measured before: internal viewer menu bar and popups light in Dark, rows y48-50 under
  its bar light (967 px a row); Find *Ignore* checkboxes black squares in Dark (a toggle changes
  0 px; Default 165 px).
- M2 (`result_before_plugins_followup.txt`): Git Client options pages, settled PictView / DB Viewer
  popups, FTP sheet pages with their tab strips, live switches Default -> Dark -> Default with
  non-modal windows open (Code View, MD View, PictView, Git Client, File Comparator, Find). The run
  was cut by the session's stop after it had finished: the registry was restored and identical
  (same SHA-256), no backup left, no program running.
- NOT DRIVEN: anything at 150 % (the program has no per-process DPI seam; the display scaling is
  the user's) - owed to a person; a hot spin (a posted mouse move draws no hot state).
- `index.tsv` rebuilt after both: 846 entries, 26 NOT DRIVEN, no duplicate id / theme, no missing file.

## Session stop and resume (2026-12-17)

The maintainer's session was stopped while the run waited for a usage limit and resumed on another
account. Found on resume: branch `512-dark-program-wide` at `53a1c921`, the lock held by this item;
the material follow-up of M1 and M2 complete but uncommitted (committed now); no
`tandemcommander.exe` running, no `%TEMP%\tc512*_backup.reg` left (the product key was restored by
each probe, verified in their logs). The implementation agents' worktrees keep their commits:
I1 `worktree-agent-aec45d5753c60095f` (5 commits), I2 `worktree-agent-a3290219041f6ffae`
(3 commits), I3 `worktree-agent-a41dfc1a8ddaf6fdb` (2 commits, finished before the stop).

## Implementation round 1 (T008-T015)

The three implementation agents worked in separate worktrees from `53a1c921`; each was resumed
after the session stop from its own committed state (no work redone).

- **I3** (`0fb15252`, merged first): F-25..F-31 in DB Viewer, Disk Map's path bar, Registry
  search's status bar, Undelete, Renamer. F-32 proposed as a capture artefact: the File
  Comparator's right pane shows its dark frame pair on screen (window DC); only a full-content
  `PrintWindow` shows the light pair. DB Viewer's `precomp.h` needed a `GetGValue` workaround for
  `/RTCc` (the macro truncates a `COLORREF` in a debug build).
- **I2** (`3cfd30dd`): pure rules `src/common/themes_controls.h` + saltests `TestDarkControls512`;
  `src/themes.cpp` checkbox glyph and overlay (radio family), list-view checkboxes, field / list
  frame subclass (rest L1, focus L2, disabled #464646), spins, date picker remap, disabled combo,
  push-button ring, group box `FrameRect` L1, etched separators L1, sheet tab insets by DPI;
  `src/gui.cpp` the cause of F-07 (the checkbox bitmap was still selected in a DC when
  `ImageList_Add` copied it - Windows then copies black) and the flat Dark `CButton`;
  `src/dialogs5.cpp` drive chips; `src/filter.cpp` (outside its list, two lines: the Find Advanced
  spin is created after the theming and is themed explicitly).
- **I1** (`3dfb0356`): `src/common/themes_menu.h` arrow / separator rules + saltests
  `TestDarkMenuArrowAndSeparator512`; the new shared header `src/common/themes_darkmenu.h` (the
  program-created menu bars of the internal viewer / PE Viewer, File Comparator and Disk Map, run
  decision R1); Code View / MD View / Git Client arrows, separator pair and the row under the bar;
  Git Client's toggle. One merge conflict in `DiskMapPlugin.cpp` (I1 and I3 both broadcast the
  theme event to the map windows): I1's thread-list broadcast kept, it now posts both
  `WM_APP_THEMECHANGED` (menus) and `WM_SYSCOLORCHANGE` (path bar); I3's `EnumWindows` copy removed.
- Checks on the merged tree: `python tools/check_encoding.py --strict` TOTAL: 0; `build.cmd full`
  BUILD SUCCEEDED (21 plug-ins, 198 language modules); saltests 661,172 checks, 0 failed.
- Open after I1: a full-content `PrintWindow` of the internal viewer still shows the light row under
  its menu bar (the window DC on screen shows 0 light px) - judged by the checkers on `-surface`.
- `review/addressed_1.md` written for the checkers.

## Material after round 1 (T016)

- Core probe `after1`, first try: started with PowerShell 7 and stopped at once (`Add-Type` of the
  capture library needs Windows PowerShell 5.1's `System.Drawing`); it failed before its registry
  backup - nothing changed. Run again with `powershell.exe`.
- Core probe `after1`, second try (12:00-12:18): the probe's guard found a foreign instance
  (`Desktop\Tandem Commander\tandemcommander.exe`, the maintainer's own copy, started 12:14:36 while
  the key was in the probe's state) during the Default pass and aborted WITHOUT restoring the key
  (backup `%TEMP%\tc512_core_backup.reg` kept). Captured: the whole Dark pass (160) and Default
  main / menus / config / part of dialogs (103). A watcher restores the key from the backup (after
  exporting the state of that moment to `%TEMP%\tc512_state_at_abort.reg`) once no copy has run for
  30 s; the remaining Default sections (`dialogs`, `viewer`, `lists`, `states`, `dpi`, `live`) run
  afterwards with `-Only`, then the plug-in probe.

## Regression hunt after round 1 (2026-12-17, the maintainer's alarm)

The maintainer reported (through another session) that many `after1` captures were blank - whole
Configuration pages without labels, buttons or the end of the tree - and set binding rules for the
rest of the run: function first, then speed, then colours; content inventory per capture; no
"artefact" without a measured proof (two capture methods, the child inventory, a run on HEAD0);
a blank-page gate and a performance gate before any verification round. The rules are stored word
for word in `review/maintainer-rules-content-first.md` and go to every agent of the run.

**Measured** (`probe/diag512_paint.ps1`, hidden desktop, HEAD0 build vs the round 1 build, Dark and
Default, results `probe/result_diag_*.txt`, captures `probe/diag_*`):

- `after1` had 15 Configuration pages in Dark still blank after 4 retries (before: 1). The probe's
  own inventory of each blank page found its controls existing and visible (e.g. Change Drive Menu:
  6 checkboxes, 2 group boxes).
- Child inventory per page: identical on HEAD0 and round 1, in both themes (e.g. General 44 / 26
  visible in Dark, 41 / 26 in Default; Change Drive Menu 124 / 26). Nothing is created hidden or lost.
- Two methods at the same moment: the probe's PrintWindow crop of the General edit was one flat
  colour while the window-DC crop showed the edit with its border; in the diagnostic runs
  PrintWindow(PW_RENDERFULLCONTENT) returned half-painted frames of Hot Paths, Confirmations and
  User Menu - in **Default** as well as in Dark - with the window DC showing the whole page with all
  buttons at the same moment. A blank `after1` capture also shows the tree only partly expanded,
  a state from seconds before the capture. Proof: on the hidden desktop PrintWindow can return a
  stale DWM frame; the content is in the program. The probes now cross-check every whole-window
  capture against the window DC and take the window DC's client area when the two differ in more
  than 1 % of the sampled pixels (the index note says so), and they write a child-window inventory
  per capture (`inventory/<id>__<theme>.tsv`, `InternalGetWindowText`, no message sent).
- Idle CPU 0 ms on every page, GDI objects equal to HEAD0.

**Two real regressions of round 1 found and fixed:**

1. *Checkbox labels cut* (content, severity 9 by the maintainer's rule): classic drawing (I2, F-09)
   put a checkbox label 2 px further right than the native one (x 258 vs 256 on General), so a label
   that fills its control lost its end ("... at one" -> "... at on"). Fix: checkboxes keep
   `DarkMode_Explorer` (the label native, pixel for pixel the HEAD0 label) and only the glyph square
   is overlaid (`themes.cpp` ThemeApplyChildEnumProc / ThemePaintOptionButton); a disabled
   checkbox's native label (#CCCCCC, F-10) is scaled to the grey text by the new pure rule
   `ThemeRemapDisabledLabel` (`themes_controls.h`, only for a disabled checkbox). Measured after:
   labels start at x 256 like HEAD0, "... at one" whole, the glyph #383838 / #969696 / #F0F0F0.
2. *List-view checkbox image list slow* (speed): the Dark state image list (F-07, 32-bit masked list
   from a DDB) cost 5.3 ms per repaint of the 30-row Hot Paths list (list 4.5 -> 9.1 ms, page 11.9 ->
   23.1 ms, +94 %). Fix: the Dark glyphs are opaque - a 24-bit list without a mask (`gui.cpp`
   CreateCheckboxImagelist). After: list 2.95 ms (state images 0.26 ms), page 12.3 ms (+3 %).
   Also the push-button ring remap now visits only the band's pixels (was every pixel of the button
   on every paint; same result, saltests compare it with the full-pass reference).

Page repaint (median RDW_UPDATENOW, ms, Dark; HEAD0 / round 1 / fixed): General 11.6 / 13.4 / 11.9;
Panels 13.3 / 13.7 / 13.9; History 8.4 / 9.0 / 8.9; Appearance 12.9 / 13.8 / 13.8; Change Drive Menu
13.3 / 14.1 / 13.6; Drives 12.8 / 12.9 / 12.3; Hot Paths 11.9 / 23.1 / 12.3. Default: unchanged within
noise (e.g. General 13.4 / 13.4 / 13.8, Hot Paths 16.0 / 15.4 / 11.7).

saltests 661,227 checks, 0 failed (55 new: the band-only remap against the reference, the disabled
label rule). Gates added: `probe/gate512.py <before> <after>` (BLANK edge density < 70 % or a
uniform image, INVENTORY of visible child windows, PERF paint time > +10 % and > 1 ms, MISSING),
fed by the probes' inventories and `inventory/perf.tsv` (a timed synchronous repaint before each
capture). Next: the whole material again on HEAD0 (`before2`) and on the fixed build (`after2`) with
the new probes, then the gates over every capture.

### Speed check of the fixed build, alternating with HEAD0 (the maintainer's question, 13:20-13:33)

The fix1 diag run reported "time to 97 % content" (PrintWindow polling) of 84-150 ms on the fixed build against
34-41 ms of the earlier HEAD0 runs, and process CPU of 16 / 31 ms per repaint. That run had no HEAD0 run under
the same conditions, PrintWindow can be stale on the hidden desktop, and the process time has a 15.6 ms tick
(16 / 31 ms = one / two ticks). The diag now also measures the time to content from the window DC (polled every
5 ms) and the program CPU in cycles (QueryProcessCycleTime), and ran alone on the machine alternating HEAD0, fixed,
HEAD0, fixed (`probe/result_diag_h1|f1|h2|f2.txt`, `probe/diag_compare.py h1,h2 f1,f2`). Median of the two runs
per build (H = HEAD0, F = fixed):

| theme | page | PAINT ms H / F | PAINTDC ms H / F | UPDATENOW ms H / F | UPDATECPU Mcyc H / F |
|---|---|---|---|---|---|
| dark | appearance | 42.0 / 37.5 | 43.0 / 47.5 | 16.7 / 15.9 | 53.6 / 50.8 |
| dark | change-drive-menu-and-drive-bar | 43.0 / 42.0 | 41.0 / 48.5 | 16.4 / 17.0 | 53.7 / 53.8 |
| dark | drives | 39.0 / 41.5 | 40.5 / 41.0 | 16.3 / 17.7 | 51.1 / 55.5 |
| dark | general | 39.5 / 40.0 | 48.5 / 44.5 | 15.1 / 16.1 | 48.0 / 51.0 |
| dark | history | 37.5 / 33.5 | 45.5 / 48.5 | 10.8 / 10.9 | 35.3 / 33.9 |
| dark | hot-paths | 38.0 / 40.0 | 54.5 / 53.0 | 16.1 / 17.2 | 50.9 / 53.5 |
| dark | panels | 41.0 / 45.5 | 48.0 / 54.0 | 17.1 / 15.9 | 54.3 / 51.6 |
| default | appearance | 41.0 / 40.0 | 45.5 / 53.0 | 17.0 / 16.8 | 54.0 / 55.0 |
| default | change-drive-menu-and-drive-bar | 43.0 / 38.5 | 53.0 / 46.5 | 17.4 / 17.6 | 56.5 / 55.5 |
| default | drives | 39.5 / 39.0 | 42.5 / 39.0 | 15.9 / 16.1 | 50.8 / 51.4 |
| default | general | 40.5 / 40.0 | 46.0 / 46.0 | 16.8 / 17.2 | 47.0 / 49.5 |
| default | history | 36.0 / 37.0 | 45.0 / 46.0 | 11.4 / 11.0 | 36.2 / 36.2 |
| default | hot-paths | 41.5 / 37.5 | 54.0 / 44.5 | 15.7 / 16.1 | 51.0 / 50.9 |
| default | panels | 40.0 / 40.5 | 43.5 / 51.5 | 16.6 / 16.1 | 52.8 / 51.6 |

Result: the fixed build is not slower. PrintWindow time to content 33-45 ms on both builds (the fix1 values did
not repeat); window-DC time to content varies +-8 ms in both directions, in Default as well, where the new code
is inactive; program CPU per synchronous repaint -5 % .. +9 % (Default -2 % .. +5 %); UPDATENOW +-1.2 ms. Within
the noise of the machine, below the +10 % gate. The PERF gate of the material (perf.tsv, `gate512.py`) checks every
captured window as well.

## Material after2 (fixed build, the probes of `ea5a9ab0`) - core

`probe/result_after2_core.txt`: 162 Dark + 163 Default captures, 10 NOT DRIVEN (as `before2`), registry restored
identical. Two rows needed a look:

- `CHECK-config-main-window` / `-appearance` Dark report "STILL blank/glyphless after the retries". The row counts
  accent-blue pixels (chroma > 60) in checked boxes: 341 / 686 on HEAD0, 21 / 46 now - the accent is gone (F-09);
  the retry heuristic expects HEAD0's blue glyph. The captures show every check mark (#F0F0F0 on #383838) and every
  label whole. Not a defect; the heuristic is HEAD0-specific.
- `DEFAULT-SAME`: 95 of 163 Default captures differ from `before2`. Classified by a tolerance pass (difference > 3
  per channel) and side-by-side images: (a) keyboard-cue underlines and focus rectangles shown in after2, hidden in
  before / before2 / after1; (b) OK / Cancel / Help strip present in one run and missing in the other (the stale
  PrintWindow frame / window-DC choice, both directions); (c) clipboard state (Edit > Paste enabled); (d) the Edit
  menu's *Advanced* arrow present only in after2 (drawn by the unchanged `menu3.cpp`, `DrawFrameControl` into a
  bitmap at start); (e) caret blink, size grip, 1-unit ClearType shifts; (f) the internal viewer's caption
  (DWM). No source file the Default path runs changed for (a), (c), (d): neither the code nor the probe touches the
  UI state, `SPI_GETKEYBOARDCUES` is 0. Proof run under the same conditions (rule 3), `-Only config -Themes Default`
  HEAD0 then fixed, back to back (`probe/result_cueh0_core.txt`, `result_cuefx_core.txt`, `captures_cueh0/`,
  `captures_cuefx/`): HEAD0 shows the same underlines now; 38 of 44 Default captures are pixel-identical between the
  builds, the other 6 are the OK / Cancel / Help strip (one page each way: a stale frame), a size-grip pixel block
  and a caret column. The keyboard cues follow the last input of the session (`UIS_INITIALIZE` at the dialog's
  start), i.e. the maintainer's keyboard or mouse on his own desktop while the probe ran. Default is unchanged.

The menus under the same conditions (`-Only menus -Themes Default`, HEAD0 then fixed, `probe/result_cueh0m_core.txt`,
`result_cuefxm_core.txt`): 68 Default captures pixel-identical. Differences: the submenu arrow of the menu's last
item (Edit > *Advanced*, Commands > *Open Folder* selected, 16 px) and two popups that closed before their capture
(1x1 files; the log says "the popup closed before its capture - opened again" - the session's input moved while the
probe ran). The last item's arrow is the very last BitBlt of a popup's paint (`menu3.cpp`, unchanged): on HEAD0 it
is in `before2` Dark and missing in `before` Dark (the same build, ink 16 vs 0 px in the arrow box), missing in
`after1` Dark and present in `after2` Dark - it depends on the moment of the capture, not on the build.

### PERF gate of after2 and the alternating Dark runs

`gate512.py before2 after2` (it now reads `index_plugins.tsv` as well): BLANK 4, INVENTORY 0, MISSING 0, PERF 88.
The PERF rows are Dark core windows (median +20 %; the core's own popup menus +25 .. +120 %, though no line of
their code changed) and Default plug-in windows (+15 .. +30 %, where the plug-ins run the unchanged system paint);
the Default core windows under the same conditions as HEAD0 (`cueh0` / `cuefx`): median ratio 1.001 (0.92-1.06).
Proof run (rule 3, performance gate): `-Only config,menus,dialogs -Themes Dark`, HEAD0, fixed, HEAD0, fixed, back to
back (`probe/result_perfh1|perff1|perfh2|perff2_core.txt`, `captures_perf*/inventory/perf.tsv`), 80 windows:

| ratio (median per window) | value |
|---|---|
| fixed / HEAD0 (mean of the two runs each) | 0.884 |
| perff1 / perfh1, perff2 / perfh2 | 0.893, 0.990 |
| perfh2 / perfh1 (the same build) | 0.749 |
| sum of the paint times HEAD0 / fixed | 777 ms / 663 ms |

The fixed build is not slower in Dark; the same build varies by 25 % between two runs minutes apart, which is the
size of the after2 deviation. Single windows above +10 % in the means: `core-menu-files-new` (one spike 7.4 ms in
perff1, 1.3 ms in perff2), `core-ctx-panel-item` (0.09 ms in perfh2: a capture of a closing popup), and
`core-config-panels-combo-focused` 14.2 -> 15.8 ms, where the same page's other captures go the other way
(`core-config-panels` 19.2 -> 15.2 ms) - noise of +-25 % per capture.

### Cost of the per-pixel remaps in Dark paint paths (performance rule 3)

`probe/remapbench/` (`build.cmd`: the real functions of `themes_menu.h` / `themes_controls.h`, a copy of
`themes.cpp`'s static `ThemeRemapGrayscaleField`), microseconds per remap of one control:

| remap (feature) | control size | /Od (Debug, what the probes run) | /O2 (Release) |
|---|---|---|---|
| hot key field grayscale remap (511) | 200x21 / 400x42 | 22 / 110 | 14 / 56 |
| disabled radio label, `ThemeDisabledEtchRemap` (511) | 300x20 / 600x40 | 46 / 184 | 7 / 28 |
| disabled checkbox label, `ThemeRemapDisabledLabel` (512) | 300x20 / 600x40 | 113 / 302 | 21 / 85 |
| push button ring, `ThemeRemapPushRing` band only (512) | 75x23 / 150x46 | 7 / 28 | 2 / 8 |

Every remap runs only for its control kind and state (a disabled label, a hot key field, a push button) and costs
well under 1 % of a page repaint (10-20 ms) per control in Release; the push ring visits only the ring band since
the regression fix. No remap runs in a list, a menu loop or a per-item path.

### BLANK 4 of the after2 gate: native plug-in menus in Default captured mid-paint

`codeview-menu-view-sub-color-scheme`, `mdview-menu-view-sub-color-scheme`, `gitclient-menu-repository`,
`gitclient-menu-view` (Default, window class #32768, system-drawn: the plug-ins' dark menu code converts items only
in Dark). The first capture of each shows the top rows only; the `-surface` (window DC) and `-wmprint` captures of
the same popup, taken right after, are whole (edge density equal to before2's). The same partial first capture
happens on HEAD0: `codeview-menu-view-sub-color-scheme` in `before` (HEAD0) 4062 edges = after2's 4062, surface 7150
in both; `mdview-menu-view-sub-color-scheme` in `plh0` (HEAD0, the control run of 14:40) 3992 = after2's 3992,
surface 6197 in both. A native menu paints row by row; a capture in the middle of that paint is partial on either
build. Not a content loss. (The plug-in control run `plh0` was aborted at 14:43 by the maintainer's own copy of the
fixed build - the probe ended its own instances and left the key untouched; the key was restored by
`restore_when_free2.ps1` once no copy had run for 30 s; `plfx` did not run.) The control `-Only gitclient,ftp` HEAD0 then fixed (`probe/result_plh0b_plugins.txt`,
`result_plfxb_plugins.txt`): `gitclient-menu-repository` 13497 / 13497 and `gitclient-menu-view` 9323 / 9323 edges
on both builds, first capture and surface alike - whole; the after2 partial captures were the capture's moment.

## UI checker iteration 1 (check_1_a.md, check_1_b.md): RETURN - and fix round 2

Both checkers returned the iteration. Their severity 4+ findings and what was done:

| finding | checker | measured / decided | fix |
|---|---|---|---|
| Dark pages with checkboxes and push buttons slower (S-1 / S-2: plug-in sheets +10 % median in two alternating pairs `shh0`/`shfx`, `shfx2`/`shh02`; core pages 12-22 %; `ftp-config-0-general` dark 6.7 -> 9.2 ms in the control) | A, B | per control (`probe/result_diag_ch_h0.txt` / `ch_fx`, `-Detail`): every Dark checkbox / push button +0.03 .. +0.17 ms; a DC + DIB section created and deleted per paint 17 us (`probe/remapbench/gdibench.cpp`), plus the offscreen render and copy | an enabled checkbox is painted straight into the target DC with the glyph square clipped out (native label, no offscreen copy); push buttons, radios and disabled checkboxes reuse one DIB per thread (`CThemeScratchDib`, nested paints get their own); pens: `DC_PEN` |
| List-view checkbox cells 3 px wider in Dark (C-1 of B, sev 9: one more character cut in a shortened column; N-1 of A) | A, B | the native state list is 13 x 13 (`probe/remapbench/lvstate.cpp`, every theme), ours was 16 x 16 | `CreateCheckboxImagelistEx(cx, cy, glyph)`; the Dark list keeps the replaced list's cell size, the glyph fills it; the Default regeneration after a live switch keeps it too |
| `core-dlg-autoconfig` Default status bar line / grip (C-1 of A, C-2 of B) | A, B | no second capture - recaptured on both builds back to back (below) | - |
| Live switch with non-modal windows not captured (N-1 of B, sev 6) | B | the section failed at its start in full runs only; alone it runs (`probe/result_livetry_plugins.txt`) | the section waits for the previous instances to end and retries once, logging what a failed start showed; the section filter `(Want $s) -and ...` (diagpopup ran in full runs) |
| The probe and the gate miss a missing button strip (N-2 of B, sev 4) | B | the window-DC fallback needed > 1 % of differing pixels; the gate ignored rectangles | the window DC is taken whenever it differs and holds more content; the INVENTORY gate compares the rectangles too (0 moved controls in after2, as checker A found) |
| `core-ctx-panel-item` slower (S-3 of A) | A, B | the control runs captured other shell menus (B) - measured again in the alternating runs of round 2 | - |

Severity 1-3 (Inbox at the close unless fixed on the way): F-10 ClearType fringes of a disabled checkbox label (A sev 3,
B sev 2) - fixed (`ThemeIsLabelTextPixel`: fringes up to chroma 128 are scaled to grey as well, saltests); the
internal viewer's light row in a PrintWindow capture only (A sev 2, B sev 1); a disabled time picker's spin keeps the
enabled look (B sev 1); Code View / MD View do not follow a live theme switch (the live run of round 2; also on HEAD0,
`captures_before` `codeview-live-1-dark`: the window stays light until reopened - sev 3).

Build after round 2: `build.cmd` BUILD SUCCEEDED; saltests 661,229 / 0 failed; `check_encoding.py --strict` TOTAL 0.
Quick check (`probe/captures_quick3`, config / lists / states, Dark): labels whole, list text at HEAD0's x, disabled
labels grey; the remaining differences against after2 are the keyboard cues of that run.
