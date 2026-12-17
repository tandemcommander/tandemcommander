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
  the key was in the probe's state - correction 19:40: that copy is the portable edition and never reads the key,
  see *The maintainer's portable copy and the probes' guard*) during the Default pass and aborted WITHOUT restoring the key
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

## Material after3 and the speed proofs of round 2 (2026-12-17 afternoon)

`probe/captures_after3/` - the build of round 2 (`7707dc4e`), full core and plug-in probes, the live section
included (it ran in the full run). Registry restored identical after every run below.

Gate `python probe/gate512.py before2 after3` (`captures_after3/gate.md`): 787 pairs, **BLANK 0, INVENTORY 0 (with
rectangles), MISSING 0, NOT DRIVEN 0**, PERF 13 (single-pass values, each settled below). Whole-run medians
after3 / before2 (`probe/perfcmp512.py before2 after3 <theme>`): Dark 0.999 (138 windows), Default 1.004 (142).

Alternating control runs, HEAD0 (`%TEMP%\tc512_before_build`) and the fixed build in the same session, ratio =
median over the windows of fixed / HEAD0 (`probe/perfcmp512.py H1,H2 F1,F2 <theme>`):

| runs | what | windows | fixed / HEAD0 (mean, best-of) | same build drift |
|---|---|---|---|---|
| `perfh3` `perff3` `perfh4` `perff4` | core config + menus + dialogs, Dark | 77 | **0.96**, 0.988 (pairs 0.948, 0.981; sums 657.8 -> 612.1 ms) | 1.003 |
| `shfx3` `shh03` `shfx4` `shh04` | plug-in configuration sheets, Dark | 21 | **0.896**, 0.913 (pairs 0.843, 1.002) | 0.905 |
| `ach1` `acfx1` `acfx2` `ach2` | core dialogs, Default | 23 | **0.995**, 0.979 (pairs 0.976, 1.027) | 1.006 |
| `diag dmh1` `dmf1` `dmf2` `dmh2` (`diag512_paint.ps1 -Main`, 15 repaints per run) | main window, Dark | 1 + 6 children | 16.96 / 17.69 ms -> 16.53 / 17.51 ms = **0.98**; CPU 48.9 / 49.6 -> 49.3 / 50.7 Mcycles | - |
| same | main window, Default | 1 + 6 children | 14.67 / 15.14 ms -> 14.58 / 15.22 ms = **1.00** | - |

Per child of the main window (Dark, median of 9, HEAD0 pair -> fixed pair): command line (ComboBox 955) 0.95 / 0.99
-> 0.93 / 0.87 ms, rebar 6.29 / 6.60 -> 6.25 / 6.16, panels 2.02 / 1.96 and 1.97 / 1.94 -> 1.77 / 1.82 and 1.75 /
1.76, scrollbars 0.28-0.33 both. `core-main-cmdline-focused` (+58 % in after3, 2 samples) and `core-main-window`
were the pass's noise: the `main` section alternated (`mainh1` `mainf1` `mainf2` `mainh2`, 2 samples each) gave
the same build 1.24 / 1.32 apart, the 15-sample diag above gives no difference.

Single windows checked:
- `ftp-config-0-general` Dark (checker S-1, 7.75 -> 61.93 ms in after2): HEAD0 6.70 / 7.00, fixed 5.51 / 7.33 ms
  (8 samples each) - the after2 value was one spike; the Git Client pages 2 / 3 are in the sheets' 0.896.
- `core-ctx-panel-item` Dark (checker S-3): HEAD0 10.97 ms (perfh3), fixed 6.73 ms (perff3); the 4th runs caught
  the closing popup (0.00 / 0.02 ms) on both builds. Not slower where both have a valid sample.
- `ach0` -> `acfx` (Default dialogs, one pair) was 1.255 for every dialog alike: that pair ran under load; the ABBA
  repetition above gives 0.995, and after3 / before2 1.004.
- `core-dlg-autoconfig` Default (checker A C-1, checker B C-2: the status bar's top line and grip missing in
  after2): the line #D7D7D7 at y 292 and 108 grip pixels are in before, before2, after1, **after3**; after2 had
  #F0F0F0 and 68. Back to back `lsh0` (HEAD0) / `lsfx` (fixed), `-Only lists -Themes Default`: all 9 captures
  pixel-identical, gate CLEAN. The after2 capture was taken before the status bar finished painting; no code of
  the status bar or of Default changed.

## Fix round 3: Dark checkboxes still slower on the Panels page (found before checker iteration 2)

Control run `diag512_paint.ps1 -Themes Dark -Pages Panels -Detail Panels`, ABBA (`result_diag_dph1/dpf1/dpf2/dph2.txt`):
the whole page HEAD0 16.9 / 15.8 ms, round 2 build 18.1 / 19.1 ms (+14 %); each enabled checkbox HEAD0 0.24-0.32 ms,
round 2 0.31-0.56 ms (+0.1..+0.25 ms; 14 checkboxes = the page's +2.3 ms). Combo boxes, the tree, the edit and the
push buttons are equal.

Root cause, measured in isolation (`probe/remapbench/chkbench.cpp`, `build_chk.cmd`; 14 `BS_AUTOCHECKBOX`,
DarkMode_Explorer, dark parent, `RedrawWindow(...UPDATENOW)` per checkbox, median of 40, two passes, hidden desktop):

| path | /Od us per checkbox | /O2 |
|---|---|---|
| native paint (HEAD0) | 200 / 226 | 196 / 205 |
| round 2: `WM_PRINTCLIENT` straight into the window DC, glyph square clipped out, glyph | 272 / 286 | 269 / 290 |
| `WM_PRINTCLIENT` into a reused 32-bit DIB, glyph, one BitBlt | **156 / 160** | **157 / 165** |
| native `WM_PAINT`, then the glyph through `GetDC` | 323 / 320 | 253 / 270 |

The native button renders faster into a memory DIB than into the window DC; the per-paint cost of round 1 was the
DC + DIB created each time, not the offscreen render. And the round 2 scratch DIB was kept only for one exact size:
the checkboxes of a page have a dozen widths, so it was recreated on almost every checkbox.

Fix (`src/themes.cpp`): every Dark radio and checkbox renders into the thread's DIB again; the DIB only grows
(rounded up to 64 x 16 px, at most 2048 x 512; a larger control or a nested paint gets a temporary one) and a control
uses its top-left part - `CThemeScratch::Stride`. `ThemeRemapDisabledLabel` and `ThemeRemapPushRing`
(`themes_controls.h`) take the row length (`stride`, default = w); saltests: a stride > w gives the stride = w result
inside w x h and never touches the pixels right of w; a stride < w does nothing.

### Control runs of chain E (round 2 build, before the round 3 change)

- Plug-in pages and windows in Default (`pdh1 pdf1 pdf2 pdh2`, `-Only sheets,filecomp,gitclient -Themes Default`,
  25 windows): fixed / HEAD0 **1.004** (pairs 1.018, 1.002; same build 1.012). B's Default plug-in rows (FTP, Git
  Client, File Comparator, PictView pages, `filecomp-window-surface`, `gitclient-window-surface`) were the after2
  pass's load.
- States + viewer + lists (`svh1 svf1 svf2 svh2`, Dark and Default, 28 windows each): Dark 1.073 (pairs 0.945,
  1.265; same build **0.763**), Default 1.164 (pairs 1.181, 1.197; same build 0.934). The 13 `core-state-*` windows
  summed (Default / Dark): before2 144.1 / 127.4 ms, after3 134.3 / 137.5, svh1 137.1 / **180.9**, svf1 171.1 /
  175.3, svf2 166.4 / 174.3, svh2 133.6 / 128.2. A load period covered svh1's Dark half through svf2: HEAD0 itself
  was 180.9 in it. The two fixed runs were back to back (ABBA), so they both fell into it. Not a measurement under
  the same conditions; repeated ABAB on the round 3 build.
- Panels page per child (`dph1 dpf1 dpf2 dph2`): `python probe/diagcmp512.py dph1,dph2 dpf1,dpf2` - page 1.138,
  the 16 buttons (14 checkboxes) 4.50 -> 6.11 ms (1.355), the static texts 0.995, the combo boxes 1.056: the cause of
  fix round 3 (above).

### Round 3 regression caught by the after4 material, and its fix

The first round 3 build (grow-only DIB, no DC reset) was checked with `diag dp3*` (per control) and then with the
full `after4` material. Pixel diff after3 -> after4 (core, Dark): 80 of 162 captures changed. The push buttons of
every dialog were drawn shifted and partly black, and checkbox labels were cut ("Save con" for "Save configuration
on exit"). Crops: `probe/round3_regression/` (rows before2 / after3 / after4).

The cause: the one kept memory DC was handed from control to control as the previous control's `WM_PRINTCLIENT`
left it: a clip region, a viewport origin. Round 2 recreated the DC with every size change, and the OK / Cancel /
Help buttons share one size, so it never showed there.

Reproduced in isolation: `chkbench.cpp` modes `grow` (labels cut at the previous control's width, the rest black)
and `growrst` (whole, the label pixels equal to the native paint); `remapbench/chk_*.png`, `chkbench2_od.out`.

Fix: `ThemeScratchBegin` resets the kept DC (clip, viewport and window origin), saves it (`SaveDC`) and clips it to
w x h; `ThemeScratchEnd` restores it.

The speed numbers of that build are void, because clipped paints are cheaper:
- `dp3*` and `dp4*`;
- the 'dib' column of the first chkbench run is valid: there all 14 checkboxes had one size.

`captures_after4` was the broken build's material and is not used. The material of the fixed build is `after5`.
Isolated cost with the reset (`chkbench2_od.out`, 14 checkboxes of 5 widths): native 147-152 us, `growrst`
135 us.

Lesson for this run: a quick visual check of the changed controls comes before any timing or full run (rule
"function first, then speed").

## Material after5 (the fixed round 3 build) and its checks

Built after the DC reset; `build.cmd` BUILD SUCCEEDED, saltests 661,241 / 0 failed, `check_encoding.py --strict`
TOTAL 0. Quick visual run first (`captures_quick4`: config, states, dialogs and lists in Dark against after3):
- 57 captures identical;
- 32 within 2 units per channel: ClearType rounding of the labels, which are now rendered into a 32-bit DIB;
- 3 differ more: the clock in two time pickers and a caret.

Per control, ABAB (`python probe/diagcmp512.py dp5h1,dp5h2 dp5f1,dp5f2`):

| page | Dark page | Dark buttons (checkboxes) | Dark edit | Default page |
|---|---|---|---|---|
| General | **0.982** | 0.957 | 0.667 | 0.993 |
| Panels | **1.012** | 0.931 | 0.789 | 0.992 |

Full material `captures_after5` (core 18:36, plug-ins 18:57; registry restored identical).

Gate `python probe/gate512.py before2 after5`:
- **INVENTORY 0, MISSING 0**;
- BLANK 1: `ftp-dlg-connect` Default;
- PERF 6 single-pass rows.

Pixel diff after3 -> after5:

| | identical | within 2 units | more |
|---|---|---|---|
| core Dark | 122 | 32 | 8 |
| core Default | 155 | 0 | 8 |
| plug-ins Dark | 202 | 27 | 12 |
| plug-ins Default | 238 | 4 | 12 |

The "more" ones:
- time pickers' clocks, carets, the fixture files' dates in panels, Disk Map and Git Client;
- the drive menu's free space;
- the submenu arrow of a popup's last item;
- the FTP configuration's caption: active in after5, inactive before (the focus);
- three partial paints, to be settled by control runs:
  - `ftp-dlg-connect` Default: the lower half (Password, Save password, Advanced, the buttons) not painted in the
    capture. Inventory identical to before2 (class, id, visible, text), the buttons visible.
  - `renamer-dlg` Dark: the third preview row without Date / Time / Path. In before2 the preview was still empty
    at the moment of capture.
  - `core-config-external-archivers-locations` Default: the OK / Cancel / Help strip, measured as dark text
    pixels in it - 243 in before / before2 / cueh0 / cuefx / after1 / after2, 0 in after3, 100 in after5. The
    inventory shows the three buttons visible. before2's note: PrintWindow was stale, the client area came from
    the window DC.

Default code paths are unchanged by rounds 2 and 3: every change is under `IsDarkThemeActive()`, except one. A
list view's checkbox images are regenerated after a live switch back to Default, and that keeps the current cell size
(13 x 13 - the native one).

### Chain H interrupted by the maintainer's own copy (19:17)

`p5h2` aborted: a foreign instance (`Desktop\Tandem Commander\tandemcommander.exe`) started. The probe did not
restore the key while that copy runs; its backup `%TEMP%\tc512_core_backup.reg` is restored by
`restore_when_free2.ps1` once no copy has run for 30 s. That script exports the state at that moment first. Done
before the abort:
- `cfh0` / `cffx` (Default Configuration, back to back): the External Archivers Locations strip is 243 text pixels
  on both builds - settled as a capture artefact. 41 of 44 captures are identical, 3 differ only by the caret.
  Timings fixed / HEAD0 0.931.
- `p5h1` / `p5f1` (core config + menus + dialogs + states, Dark, 92 windows): 1.009.
The rest of the chain runs once the key is restored.

### The maintainer's portable copy and the probes' guard (19:20-19:40)

The maintainer (through a peer session) said the copy that stops the probes, `Desktop\Tandem Commander`, is the
portable edition (feature 428). The portable edition keeps its configuration in a private hive and never touches
`HKCU\Software\Tandem Commander`. Measured before relying on it:
- The copy's folder has `README-portable.txt` and `settings\tandemcommander.reg`. Its private hive is
  `%TEMP%\TandemCommander-portable-1ae6db651c7b3818\session.dat`.
- Its configuration differs from the key: `czech.slg`, Light, Recycle Bin on, left panel `C:\`. The key held the
  probe's configuration: `english.slg`, Dark, Recycle Bin off, `%TEMP%`.
- While it ran and saved its settings file (19:30:18), the key's hash stayed
  `F80D540D...B2814E8BFA` at 19:33:57, 19:35:07 and 19:36:49.
- The key's last write (every subkey of `Settings`) was 19:21:20, with the probe's values, so not the portable copy.
  The writer is not identified: the aborted probe ends its own instance with `Stop-Process -Force`. Not repeated
  since.
- The statement of 12:14 ("the copy loaded the probe's settings") was wrong for this copy.

The guard is changed accordingly. `probe/tc512_foreign.ps1` decides which copies count:
- A copy counts as portable only with both marker files next to its exe.
- A copy whose path cannot be read, and every other copy (an installed or a built one), still counts as foreign.

The core, plug-in and diag probes use it at their start and in `Guard-Mine` / `Guard`; so do the restore watcher and
the chains. The probes find windows only by their own process ids (`EnumWindows` + `GetWindowThreadProcessId`
against `$Started`), on their own hidden desktop, and end only their own pids. The maintainer's windows are
neither seen nor driven.

The key was then restored from the probe's backup at 19:37:45, the state of that moment exported to
`%TEMP%\tc512_state_at_abort_20261217_193745.reg`. Identical: SHA-256 AB741BA6...555424F, the known
pre-probe state. The control runs continue with the portable copy open.

### Checker iteration 2 returned (both checkers RETURN) - work on the returns (19:40-)

The reports are `review/check_2_a.md` and `review/check_2_b.md`. They returned four findings of severity 4 or more:
- **C-1** (severity 9): in Default, OK / Cancel / Help and the size grip are not painted on the Viewers page
  (after2, after3, after5) and on External Archivers Locations (after3, after5).
- **C-2**: the lower half of `ftp-dlg-connect` in Default is not proven.
- **S-1**: Plugins Manager is +20 % and Change Attributes +14 %. The per-control timings do not cover their
  disabled and tri-state checkboxes.
- **N-2**: the gate cannot see a missing button strip.

Severity 1-3 returns, for the Inbox unless fixed on the way:
- a light row in the viewer's PrintWindow capture;
- the disabled time-picker spin;
- ClearType fringes on disabled combo text;
- the FTP disabled Password field shows its text in Dark (also on HEAD0);
- a 17-px light segment under the internal viewer's / PE Viewer's menu bar over the scrollbar column (F-03);
- Code View / MD View live switch.

**N-2, the gate sees a control that is not painted.** `probe/gate512.py` has a new gate, CONTROL. For each visible
child window of the captured window, present in both inventories with the same rectangle, it compares the edge
pixels of the child's crop before and after. A child with at least 30 edges before and under half of them after
fails. Crops of a control and child dialogs are skipped.
- before2 -> after5: exactly the returned cases. `core-config-viewers` Default: OK, Cancel, Help and the grip,
  549 -> 0 edges. `core-config-external-archivers-locations` Default: Cancel, Help and the grip.
  `ftp-dlg-connect` Default: 8 buttons.
- The run takes 2.5 min for 787 pairs. The old `gate.md` of after5 is kept as `gate_from_before2.md`.

**C-1, measured across every run.** The edges of the OK button's rectangle on the Viewers page, Default:

| HEAD0 | edges | fixed | edges |
|---|---|---|---|
| before | 549 | after1 | 549 |
| before2 | 549 | after2 | 0 |
| before3 (19:41, today's probe) | 549 | after3 | 0 |
| cfh0 (config only) | 549 | after5 | 0 |
| cueh0 | 549 | cffx (config only) | 549 |
|  |  | cuefx | 549 |

The strip on the General page was missing in `before` (HEAD0) and in `after1`. So HEAD0 has shown the same symptom,
on another page. The fixed build shows it on Viewers in every full run since round 1. It does not show it in the
config-only runs.

It is not a PrintWindow artefact. The capture's cross-check (`FxTruthful`) takes the window DC whenever it differs
and holds more content. These captures carry no such note, so the window DC lacked the strip as well. Two capture
methods agree. The capture comes after `RedrawWindow(...ALLCHILDREN|UPDATENOW)`, a 400 ms wait, another redraw
inside `Whole` and up to five captures 80 ms apart that must be equal. So the buttons stayed unpainted for more
than a second.

Ruled out:
- The inventories of before3 and after5 are the same: OK, Cancel, Help, the grip and the separator, all visible,
  same rectangles. The page dialog (238,69,687,697) does not overlap the strip.
- The keyboard-cue state is not linked. before3 and after2 show the underlines, the others do not, and the strip
  is missing or present in both groups.
- `ThemeApplyToDialog` is a strict no-op in Default (never darkened). Every subclass of feature 512 is installed
  only in Dark. The Default-reachable changes are `CreateCheckboxImagelistEx` and the CButton Dark branch (Dark
  only); neither is on these pages.

The full run differs from the config-only runs: the Default pass runs the `main` and `menus` sections first.

Next measurement: the core probe's new STRIP row (`Strip-Check`, every Configuration page). When a dialog button
is unpainted in the capture, it records:
- the button's edges in the window DC now;
- `GetUpdateRect` of the button (a paint pending?);
- the holder's style and update region;
- the button's edges after `RedrawWindow` of the button alone.

A `STRIP-SUMMARY` row counts the pages. Runs: `-Only main,menus,config -Themes Default`, alternating fixed / HEAD0.

**S-1.** `probe/diag512_paint.ps1 -Dialogs "748,815"` opens each dialog by its command after Select All. It times
9 synchronous repaints of the whole dialog, then 9 of each visible child, with the style and enabled state of each.

**FTP Password field shown as plain text when disabled (Dark).** Checker A, severity 2, also on HEAD0. The flat
repaint of a disabled edit (`ThemeFlatDisabledEditSubclassProc`) drew `GetWindowTextW` as it is. It now masks an
`ES_PASSWORD` edit's text with its password character (`EM_GETPASSWORDCHAR`, U+25CF when none) through
`ThemeMaskPasswordText` (`themes_controls.h`, 3 saltests checks), and wipes the copy (`SecureZeroMemory`) before
freeing it. Built 19:53; saltests 661,244 checks, 0 failed; `check_encoding.py --strict` 0.

**C-1 root cause, measured (chain K, 20:13-).** STRIP rows, `-Only main,menus,config -Themes Default`, alternating:

| run | build | pages with an unpainted dialog button |
|---|---|---|
| stf1 | fixed | 1 of 30 (External Archivers Locations) |
| sth1 | HEAD0 | 1 of 30 (Packers in Pack Dialog Box) |
| stf2 | fixed | 0 of 30 |
| sth2 | HEAD0 | 1 of 30 (Alternate Viewers) |

Every row reads the same. In the capture: OK 0, Cancel 0, Help 0 edges. In the window DC a moment later: 202, 296
and 248 edges. No update region pending on the buttons or on the holder. After `RedrawWindow` of each button
alone: the same 202, 296, 248.

So the buttons were painted shortly after the capture with no repaint asked for. The capture had caught a
transient state, and HEAD0 shows it as often as the fixed build.

The probe causes it itself:
- `Whole()` calls `FxMeasure()` right before `PrintWindow`.
- `FxMeasure` is the timed `RedrawWindow(INVALIDATE|ERASE|FRAME|ALLCHILDREN|UPDATENOW)` of the performance gate.
- Across threads it returns before every child of the other thread has painted. The holder's background is
  erased, and the buttons are not painted yet.
- The stability loop repeats `Whole()`, so each capture re-invalidates and lands in the same phase. The
  "stable" capture is then stably partial.

The Default paint time of the affected pages is not higher on the fixed build: Viewers before2 14.48 ms, after5
14.18 ms; External Archivers Locations 8.61 vs 8.33 ms.

The same transient explains `ftp-dlg-connect` Default in after5 (C-2): the dialog painted down to the Password
label, the rest not. That happened in one fixed run of five; after2, after3, plfxb and every HEAD0 run were
complete.

**Probe fix (both probes, `FxSettle`).** After the timed repaint, the capture waits up to 3 s, untimed, until:
- the window's thread answers `WM_NULL`, so it is back in its message loop;
- no visible window of the tree has an update region.

The timing values are unchanged because the wait comes after the stopwatch. It is in use from p5f2 on: the
running chain read the scripts at each run's start. The material is captured again as after6 with it.

**S-1 measured (diag `-Dialogs "748,815"`, Dark, ABAB dgh1 dgf1 dgh2 dgf2).** Median of 9 whole-dialog repaints:

| dialog | HEAD0 | fixed | ratio |
|---|---|---|---|
| Change Attributes (748, Select All) | 10.62 / 10.57 ms | 11.23 / 11.00 ms | 1.05 |
| Plugins Manager (815) | 12.81 / 12.95 ms | 13.49 / 13.37 ms | 1.04 |

Sum of the per-child medians: 748 1.044, 815 1.056. The largest single costs:
- the disabled checkbox of Plugins Manager (2621): 0.23 -> 0.46 ms, the disabled-label remap;
- the disabled time pickers of Change Attributes: +0.06 to +0.23 ms, the 511 grayscale remap.

Both dialogs are inside the +10 % gate. The +20 % / +14 % of iteration 2 came from one capture pair under load.
The HEAD0 runs before2 and before3 of the same build differ in 120 PERF entries of the gate, so a single pair
proves nothing either way.

**PE Viewer configuration list (CONTROL gate before3 -> after5, Dark).** Edges 1848 -> 729. This is the intended
border change: the list's white frame is now L1. It is also the keyboard-cue state: an empty list shows a dotted
focus rectangle only when cues are on, 1450 / 1848 / 1223 depending on the run. The content is complete (seen in
`scratchpad` montage before3 / after5 / shfx2 / shh03). Not a loss.

**F-03 remaining segment (checker B, severity 2), fixed.** The 1-px row under the dark menu bar was painted from the
client's left to its right edge. A vertical scrollbar is non-client, so its 17-px column kept the light row
(#F0F0F0 at y 50, x 975-991, internal viewer and PE Viewer).
- New pure rule `ThemeMenuBarLineRight` (`themes_menu.h`, 4 saltests checks): the row ends at the frame's inner
  right edge (window width minus the left border width), never left of the client's edge.
- Used by all four painters: `ThemeDarkMenuPaintBarLine` (internal viewer, File Comparator, Disk Map) and the
  `DarkMenuPaintBarLine` copies of Code View and MD View.

**Control runs p5 / st5 (chain K) and a second probe artefact.**
- `perfcmp512.py st5h1,st5h2 st5f1,st5f2 default`: median mean ratio 0.873. The pairs are 0.784 and 0.986; the same
  build differs by 0.828 between its two runs.
- `perfcmp512.py p5h1,p5h2 p5f1,p5f2 dark`: median mean ratio 1.106, best-of 1.021. The pairs are 1.011 and 1.215;
  the same build differs by 1.028.

The fixed build's sections took twice as long on the wall clock:

| section | HEAD0 p5h1 / p5h2 | fixed p5f1 / p5f2 |
|---|---|---|
| config | 67 s / 67 s | 168 s / 171 s |
| states | 54 s / 55 s | 111 s / 115 s |

Cause:
- `Config-Capture` retakes a capture up to 4 times when a checked checkbox "has no glyph".
- It judged the glyph by saturated pixels (chroma > 60), the accent-blue fill.
- Feature 512 (F-09) made the Dark check mark neutral: #F0F0F0 on #383838, no accent.
- So 15 Configuration pages of every fixed Dark run were retaken 4 times, noted "STILL blank/glyphless". HEAD0
  had 1 such page.

The glyph is there. The enlarged crops `core-config-general-checkbox-checked__dark` / `-unchecked__dark` of after5
show the white mark in the grey box. The retakes only add repaints, which also feed the timing medians of those
captures.

Probe fix: a mark is now saturated pixels (Default) or at least 8 light pixels (luminance >= 200) inside the box's
first 14 columns (Dark), `P512.Light`. In use from after6 on, with a fresh ABAB pair p6h1 p6f1 p6h2 p6f2 under the
fixed probe.

Seen on the way: "Allow only one instance of Tandem Commander at once" on Configuration > General is cut at the
control's right edge ("... at one"). It is the same in before3 and after5, Dark and Default: the last ink column is
278 of 285 in all four. It is pre-existing, from the dialog template's control width, and goes to the Inbox.

**Build 20:43** with F-03 and the password mask: saltests 661,248 checks, 0 failed; `check_encoding.py --strict` 0.
Code View, MD View and File Comparator rebuilt. Chain L (after6 core and plug-ins with the fixed probe, then p6
ABAB) started 20:45.

**Correction (21:20): `FxSettle` does not remove the unpainted strips.** after6 core (with `FxSettle`) still has one:
`STRIP-config-hot-paths` Default, all three buttons with 0 edges in the capture. In the window DC a moment later they
have 202 / 296 / 248 edges, with nothing pending.

So the state is not a pending paint. The statement above ("the capture landed in the same phase of the probe's own
repaint") is too narrow. The plug-in probe captures without a timed repaint right before `PrintWindow`, and
`ftp-dlg-connect` (after5) and `undelete-dlg-restore` (after6) were partial there too.

What stays measured:
- The state follows a cross-process `RedrawWindow(INVALIDATE|ERASE|ALLCHILDREN|UPDATENOW)` of a dialog.
- HEAD0 shows it as often as the fixed build in the same mode: sth1 1/30, sth2 1/30, stf1 1/30, stf2 0/30, after6
  1/30, and HEAD0's `before` run lost the General page's strip.
- The window DC holds the buttons shortly after, with no repaint asked for.

A likely mechanism, not proven: the Configuration holder has no `WS_CLIPCHILDREN` (style 0x94CC08CC), so a late
erase of the holder can paint over children that are already valid. It is the same code on HEAD0, and a user does
not send such repaints. It is not a regression of this feature.

**Probe change for complete material (`Fix-Unpainted`, both probes).** When a capture shows a visible push button of
the window with under 20 edge pixels (`UnpaintedButtons`), the probe:
- takes the capture again from the window DC without a repaint, up to 3 tries 500 ms apart;
- notes it in index.tsv ("N push button(s) unpainted in the capture after the timed repaint - captured again from the
  window DC without a repaint");
- keeps a capture that is still missing buttons, with the count in its note.

The material is captured once more as **after7** (core 21:40 and plug-ins).

**Results of chain L.**
- p6 ABAB, Dark, `-Only config,menus,dialogs,states`, with the fixed glyph check: median mean ratio 1.006, best-of
  1.006; pair 1 1.019, pair 2 1.005; the same build 1.001.
- Sections are now equal: config 68 / 68 / 67 / 68 s, states 54 s in all four runs.
- F-03 in after6:
  - The 17-px segment at y 50, x 975-991 is gone from `core-viewer-window-surface__dark` and from
    `peviewer-window-surface__dark` (window DC). It was there in after5.
  - The internal viewer's PrintWindow capture lost its 984-px light row as well.
  - PE Viewer's PrintWindow capture still has it while its window DC is clean: capture only, severity 1, Inbox.
- FTP disabled Password field in Dark: after6 shows bullets; before3 and after5 showed `anonymous@example.com`.
- Gate before3 -> after6, one pass each (20:45-21:19): INVENTORY 0, MISSING 0.
  - CONTROL 3: the Hot Paths Default strip above; `undelete-dlg-restore` Default partial (old probe, no retake);
    the PE Viewer list (intended, above).
  - PERF 48, of them 22 in Default, whose code path is unchanged. A single pass under load. The ABAB pairs are the
    measurement.

**Material after7 (chain M, core 21:40-21:51, plug-ins -22:13)** with `Fix-Unpainted`. Gate before3 -> after7, 820 pairs:
- INVENTORY 0, MISSING 0.
- CONTROL 1: the PE Viewer list, intended, see above.
- BLANK 7:
  - 4 Dark crops differ only by before3's keyboard-cue focus rectangles; before2 and after7 have none.
  - 3 Default native popups (Git Client Actions, MD View Color Scheme, PE Viewer Convert) are partial in the
    PrintWindow capture only. Their `-surface` and `-wmprint` captures of the same run equal before3's edge counts.
- PERF 39 (33 Dark, 6 Default), single pass.

Retaken from the window DC:
- Configuration Tabs, Viewers and Command Shell, Default.
- `sftp-dlg-connect`: button 614 (27 x 20) has 15 edges in before3 too; a false alarm, both identical.

STRIP-SUMMARY 0 / 30 in both themes. Sweep after6 -> after7: 634 identical, 15 within 2, 171 more. The "more" ones
are cue underlines, times, captions, the popups and the retakes; `renamer-dlg` was checked by montage.
`review/addressed_4.md` is complete. Checker iteration 3 judges after7.

### Checker iteration 3

**Checker A (`review/check_3_a.md`): ITERATION PASS.**
- Content: no loss in either theme. All 820 inventory pairs are identical; a per-control sweep stricter than the gate
  found only the requested colour changes and before3's cue focus rectangles.
- Unpainted strips counted over every Default run: HEAD0 10 in 7 runs (1.43 per run), fixed 14 in 10 (1.40). After7
  has every strip.
- Speed: none over the gate. p6 1.006; dialogs 1.049 / 1.043.
- F-nn: DONE 27, statuses confirmed 8, no RETURN. The previous iteration's items are all verified.
- New, all below severity 4:
  - N3A-1 (2): a capture retaken from the window DC shows wallpaper in the title bar; the client area is
    pixel-identical to before2. This is a limitation of the probe, not of the program. The detector also counts
    small or disabled buttons.
  - N3A-2 (1): the internal viewer's PrintWindow light row is back in after7. `addressed_4.md` is corrected: after6
    only; the window DC is clean in both.
  - N3A-3 (2): the Plugins Manager disabled checkbox label is remapped on every paint (0.23 -> 0.46 ms), inside the
    gate. Inbox.

## Review

### Refute-first review (step 7, launched 22:20 on dacd8c1e): NO MUST FINDINGS; NO FUNCTIONAL REGRESSION FOUND

Checked by the reviewer:
- **Decisions:** all five followed. The 511 items are untouched, and the File Comparator Colors page is not fixed,
  as decided.
- **Tests:** saltests built in a separate worktree, 661,222 checks, 0 failed.
- **Negative control:** `ThemeMaskPasswordText` masking nothing and `ThemeFieldRingsCoverEdge` loosened give 5
  failures (saltests.cpp 34115-34124). The tests catch both.
- **Speed recomputed:** p6 1.006, dialogs 1.049 / 1.043. "Default unchanged" rests on the code: every subclass is Dark
  only, and the Default branch of `CreateCheckboxImagelistEx` is the same as before. st5 is noise (same-build drift
  0.828).
- **Code found sound:**
  - the kept scratch DIB: DC reset, SaveDC / RestoreDC, nesting, per-thread lifetime, no GDI leak, the cap;
  - password masking with `SecureZeroMemory`;
  - the border shortcut, which applies only with no scrollbar and all four insets equal to the rings;
  - the shared viewer menu across threads: one lock, data retired not freed, consistent lock order;
  - the plug-in message ids and menu restores;
  - the list-view state image list replacement.

SHOULD and NOTE findings, decided by the maintainer's rule that a round with only severity 1-3 findings goes to the
Inbox and the run closes:
- **SHOULD 1, severity 3, Inbox; a person check is added.** The checkbox and push-button overlays repaint after a
  check, state or enable change, but not after `WM_SETFOCUS` / `WM_KILLFOCUS` / `WM_UPDATEUISTATE`. If the native
  control draws those changes straight on the screen, the glyph could show the old look until the next repaint.
  Cosmetic, not proven. The captures go through the overlay, so they cannot show it.
- **SHOULD 2, severity 2, Inbox; the same as checker A's N3A-3.** The disabled checkbox label remap runs on every
  paint (0.23 -> 0.46 ms for one control). Dialogs stay within +5 %.
- **NOTEs, recorded in the closing report:**
  - the password text is read before it is masked (the length would suffice);
  - the viewer menu's retired paint data, about 100 small records per Dark -> Default switch while a viewer is open,
    are freed only in `ReleaseViewer`;
  - File Comparator / Disk Map keep up to 16 menu fonts after unload;
  - the kept DIB holds up to 4 MB per GUI thread;
  - the per-control rises of the 511 date-picker remap.

`git status --short` after the review: only this run's `fix-log.md` / `addressed_4.md`. The reviewer removed its
worktree.

## Privacy finding N-B (checker B, iteration 3): the maintainer's screen in window-DC captures - fixed, history rebuilt

**What.** On the hidden desktop, a BitBlt from `GetWindowDC` of a captioned top-level window returns the frame DWM
draws (title bar, borders) not from the window but from the maintainer's real screen at that place. Checker B found
a browser window with readable tab titles in eight after7 captures. after6 and older runs show the wallpaper or
other screen content there. Measured against the PrintWindow siblings (scratch `leakscan.py`, 1,334 `-surface` pairs):
- The difference sits only in the frame: top 31 rows, 8 px at the left, right and bottom.
- Popup menus and control crops have no DWM frame. Their bands equal the PrintWindow capture.
- The interior differences are partial paints (a WebView2 area flat in the window DC, the File Comparator focus
  frame). None of them is screen content.

**Root cause fixed in the probes.** `MaskFrame` (dark512_core / dark512_plugins / diag512_paint) runs in every
`Surface()`. For a captioned, non-child window it fills grey everything outside the client area, but keeps the menu
bar. Measured on a test form of our own (numbers only, nothing saved): client origin (8,31) gives a mask of 31 rows
at the top and 8 px at the sides. With a menu, the client origin is (8,51), the mask is still 31 rows and the menu bar
stays.

**Files.** `probe/privacy512.py` masks the same frame (31 / 8 px, grey 128) in every window-DC capture. It finds them by
name (`-window-surface__`, `__surface.png`, `diag-surface.png`) and by the run index notes for the window-DC retakes
(`captured again from the window DC`, `read from the window DC (BitBlt)`). That is 242 tracked and 74 untracked files;
`--check` reports 0 unmasked.

**History.** A masking commit alone would leave the leaked blobs in the branch history. On the maintainer's
instruction (relayed by their session, 2026-12-17), the unpushed branch was rebuilt:
- Backup: `backup/512-before-rewrite` = 77dcd2a5. It still holds the leaked blobs and must be deleted by the
  maintainer before any push.
- `probe/rewrite512.py a3e853aa 77dcd2a5` rebuilt all 36 commits with each window-DC capture masked. It keeps the DAG
  (three merges), the messages, authors and dates. 181 distinct blobs were masked; the new tip is 994b2e8c.
- The branch ref was moved with `git update-ref` (compare-and-swap from 77dcd2a5).
- The tree is byte-identical: `git diff backup/512-before-rewrite HEAD` is empty for the whole tree, so also for
  `src` and `tools`.

**Verified** with `probe/verify_privacy512.py a3e853aa 994b2e8c 77dcd2a5`:
1. 117 window-DC capture blobs in the new range, 0 unmasked.
2. 181 unmasked blobs in the old range; one is still reachable. Its content is the same as
   `captures_after2/dbviewer-menu-1__default.png`: the plug-in's `diag-surface.png` was a popup menu with no frame,
   so it was masked only because of its name.
3. 1,504 PNG blobs scanned. Seven whole-window captures have a many-coloured outer ring. All seven are native popup
   menus (`core-ctx-panel-item`, `core-menu-files-new`); I looked at them, and they contain no desktop.
   NOTE: the shell context menu captures list the shell extensions installed on the maintainer's machine. That is
   product content, not the screen, but it goes to the closing report for the maintainer.

**Feature 511 (already in main).** `pvdark511_probe.ps1` `HkSurf511.Surface` takes the same kind of capture. The eight
`captures_after8/hotkey_*.png` show the maintainer's wallpaper in the top 31 rows and the frame; no other window is
visible. Reported to the maintainer's session. main is not rewritten here; the maintainer decides.
Other probes in main that read the screen (`CopyFromScreen` / `GetDC(0)` / `GetWindowDC`: 071, 081, 404, 405, 413,
423, 458) are not checked by this run. They go to an Inbox item and a person check.

## Checker B iteration 3 and the close

**Checker B (`review/check_3_b.md`): ITERATION PASS.**
- Content: no loss in either theme.
- F-nn: 25 DONE and 9 statuses confirmed; F-33 is improved to 3.19:1.
- RETURN, severity 2: F-18 on the Confirm Delete box only (white default-button ring, also on HEAD0). Inbox.
- New:
  - N-B (3, privacy): fixed above;
  - N-C (2): the gate misses partial popups;
  - N-D (1): viewer activation in Default;
  - N-E (2): the disabled push-button text;
  - N-F (1): sunken header strips.

  All go to the Inbox; N-C and N-D share one item.
- Open point, the slow Dark config section in after6 / after7: answered by the alternating p6 runs. The config
  section took 68 / 67 s on HEAD0 and 68 / 68 s on the fixed build; dialogs 90 s and states 54 s in all four runs.
  It was load, not the program.

Every finding left is severity 1-3, so by the maintainer's rule the run closes. 16 Inbox items and 3 lines of the
release checklist were added (see `closing-report.md`). `CLAUDE.md` got one line under *Working method*: a committed
capture never shows the screen outside the probe's window.
