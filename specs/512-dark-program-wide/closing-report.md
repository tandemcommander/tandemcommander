# Closing report - 512-dark-program-wide
Backlog item: dark-theme-code-view-md-view-chrome-and-program-wide-review - Dark theme: Code View and MD View chrome, black submenu arrows, program-wide review
Outcome: closed

## What changed

The run followed the system the item's first decision asks for. It is written in `fix-log.md` (*The system*)
before any fix:
- material agents captured every window, dialog, menu and control state of the core and the shipped plug-ins in
  Dark, with Default as the control;
- three independent UI reviewers judged them (A 23, B 22, C 28 findings);
- one coordinator merged them into 35 findings, F-01..F-35, with one Dark palette table and one rule per control kind
  (`review/consolidated.md`);
- implementation agents worked in three packages;
- two UI checkers per iteration verified the result over three iterations, until ITERATION PASS from both.

In Dark (Default runs the old code everywhere):
- **Menus (I1):**
  - submenu arrows are drawn in the row's text colour: #F0F0F0, selected #FFFFFF, disabled #969696. They were black
    in Code View and MD View;
  - popup separators are the core's etched pair (#1A1A1A over #464646);
  - the 1-px row under every menu bar takes the menu-bar colour, over the scrollbar column too (F-03,
    `ThemeMenuBarLineRight`);
  - the white native menu bars of the internal viewer (also PE Viewer's window), File Comparator and Disk Map are
    dark owner-drawn menus through one shared header, `themes_darkmenu.h`. They are restored on a switch to
    Default;
  - Git Client's toggle items follow the checkbox rule.
- **Core controls (I2):**
  - checkboxes, including list-view and tree checkboxes, have one Dark glyph: inside #383838, border #969696, mark
    #F0F0F0. There is no accent blue, and the disabled state is flat. The black checkbox strip of Configuration >
    Confirmations is gone;
  - field, combo, list and tree borders: #555555 at rest, #969696 focused, #464646 disabled. There is no white
    focus line and no light list frame;
  - group box frames and dialog separators use the structure line #555555;
  - spins and date pickers are dark;
  - owner-drawn core buttons are flat;
  - push buttons have the #555555 ring (#969696 when focused or default);
  - the sheet tab strip's insets are scaled by DPI;
  - the Change Drive Menu chips are readable.
- **Other plug-ins (I3):**
  - DB Viewer: selection, current cell, frame, scrollbars, rebar and glyphs;
  - Disk Map path bar, the Registry Editor search status bar, the Undelete list, and Renamer's dimmed column.
- **Speed rounds 2 and 3:**
  - Dark checkboxes are drawn through one kept DIB per GUI thread. The DIB only grows (capped at 4 MB) and its DC
    is reset on each use;
  - push buttons and list checkbox cells are drawn in the native size;
  - an edit border is drawn alone when its rings cover the edge.
- **Found on the way:** a disabled password field in Dark showed its text in clear (on HEAD0 too). It is now masked
  with its password character and the copy is wiped (`ThemeMaskPasswordText`, `SecureZeroMemory`).
- Pure rules live in `src/common/themes_controls.h` / `themes_menu.h` with saltests.

The 511 items named in the decisions:
- *dark-theme-group-box-frames-are-nearly-invisible*: **fixed** (F-16). Group box frames read #555555, 1.85:1 on the
  face, on 12 core pages and the plug-ins (checker B, iteration 3).
- *dark-theme-pictview-zoom-dialog-combo-box-shows-a-white*: **fixed** (F-12, the combo rule). The white focus frame
  is now #969696. The text selection inside the field stays the system blue: Windows draws it (limit F-21).
- *dark-sheet-tab-strip-icon-inset-and-selected-tab-growth-do*: **fixed by code** (F-20, `ThemeDpiScaleInset`) and
  verified at 96 DPI. 150 % is owed to a person (a line of the release checklist).
- *file-comparator-settings-the-colors-page-blocks-a-repaint-in* (Next #2): taken into account (F-35, the next
  item). Not fixed here, as decided.

## Measurements (before / after, commands)

Probes `probe/dark512_core.ps1` and `dark512_plugins.ps1` on the hidden desktop, with gates by `probe/gate512.py`.
- HEAD0 a3e853aa was built in `%TEMP%\tc512_before_build`; the fixed build is `build\tandemcommander\Debug_x64`.
- Material: before, before2 and before3 on HEAD0; after1 .. after7 on the fixed builds. That is 820 captures per
  full run, both themes.
- Gate before3 -> after7:
  - INVENTORY 0 and MISSING 0;
  - CONTROL 1: the intended PE Viewer list border;
  - BLANK 7, each explained: cue rectangles in before3, and PrintWindow-only partial popups whose -surface /
    -wmprint siblings are complete;
  - PERF 39 rows from a single pass, answered by the alternating runs.
- Speed under the same conditions, alternating with HEAD0 (ABAB), performance rule "Dark within +10 %":
  - Dark `-Only config,menus,dialogs,states` (p6): median ratio 1.006, pairs 1.019 / 1.005. The sections are equal
    in all four runs: config 68/67 s HEAD0 against 68/68 s fixed, and dialogs 90 s and states 54 s in all four
    runs. This also closes checker B's open point about the slow after6 / after7 config section, which was load;
  - dialogs with nine UpdateNow each (dg): Change Attributes 1.049, Plugins Manager 1.043;
  - Default (st5): 0.873, which is noise (same-build drift 0.828). The Default branches are unchanged in code.
- Unpainted button strips on Default captures, a capture timing artefact on both builds: HEAD0 10 in 7 runs (1.43 per
  run), fixed 14 in 10 runs (1.40). The probes retake them, and after7 has every strip.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `build.cmd full` (Debug x64) built at 20:43 with every change.
- saltests 661,248 checks, 0 failed. The reviewer's separate worktree had 661,222 / 0; a negative control (the
  masking and ring rule loosened) gave 5 failures.
- `python tools/check_encoding.py --strict`: TOTAL 0.
- Plug-in ABI unchanged: nothing under `src/plugins/shared/spl_*.h` changed (FR-012). No UI string was added or
  removed.
- Probes: see *Measurements*. The privacy verification is under *Privacy finding*.

## Reviews (findings and what was done)

- UI checkers, two per iteration (decision 5):
  - iteration 1: RETURN; fix round 2;
  - iteration 2: RETURN (C-1 traced to the probe capture, S-1 measured, F-03 segment, disabled password); fixed;
  - iteration 3: **ITERATION PASS from both** (`review/check_3_a.md`, `check_3_b.md`).
    - A: 27 DONE and 8 statuses, no RETURN.
    - B: 25 DONE, 9 statuses, and one RETURN of severity 2 (F-18 on Confirm Delete only, also on HEAD0), which goes
      to the Inbox.
    - Every remaining finding is severity 1-3, so by the maintainer's rule they went to the Inbox.
- Refute-first review (step 7): **no MUST findings, no functional regression.** Its two SHOULD findings (focus / UI-
  state repaint of the overlays, the disabled label remap per paint) went to the Inbox, plus a person check.
- NOTEs (no action):
  - the password text is read before it is masked;
  - the viewer menu's retired paint data (about 100 small records per theme switch with a viewer open) are freed
    only in `ReleaseViewer`;
  - File Comparator / Disk Map keep up to 16 menu fonts after unload;
  - the kept checkbox DIB holds up to 4 MB per GUI thread;
  - the per-control rises of the 511 date-picker remap.

### Privacy finding N-B (checker B): the maintainer's screen in probe captures - fixed

On the hidden desktop, a BitBlt from the window DC of a captioned top-level window returns the real screen in the
frame DWM draws. Eight after7 captures showed a browser window with readable tab titles; older runs showed the
wallpaper.
- **Root cause fixed:** `MaskFrame` in every probe `Surface()` fills the frame grey, keeping the menu bar. It was
  measured on a test form.
- **Files:** `probe/privacy512.py` masked 242 tracked and 74 untracked window-DC captures.
- **History:** this branch was never pushed. On the maintainer's instruction it was rebuilt with
  `probe/rewrite512.py`:
  - 36 commits, with the DAG, messages, authors and dates kept;
  - 181 blobs masked;
  - the tree is byte-identical to the old tip (`git diff backup/512-before-rewrite HEAD` empty).
- **Verified** with `probe/verify_privacy512.py`:
  - all 117 window-DC capture blobs in the new range are masked;
  - no leaked blob is reachable. The one shared blob is the same content as a popup menu capture with no frame;
  - all 1,504 PNG blobs were scanned, and the 7 whole-window outliers are native popup menus.
- **Still open, outside this run:**
  - `backup/512-before-rewrite` keeps the old blobs and must be deleted by the maintainer;
  - feature 511 (in main) has the same leak, wallpaper only, in eight `captures_after8/hotkey_*.png`. It was reported
    to the maintainer's session; main was not rewritten;
  - other earlier probes that read the screen go to an Inbox item.
- The shell context menu captures list the shell extensions installed on this machine. That is product content; the
  maintainer decides whether it may be published.

## Owed to a person (the lines added to the release checklist)

Three lines were added to `manual-checks-owed-before-the-next-release`:
- Dark at 150 % DPI: checkbox glyphs, spins, the sheet tab strip and the viewer menus;
- Dark hover and focus on a real screen: spin and push-button hot state, and the checkbox overlay after Tab and Alt;
- before the next push: no capture shows the maintainer's desktop. Delete `backup/512-before-rewrite`, and decide on
  the 511 captures and the shell context menu captures.

CHANGELOG: `CHANGELOG.md` has no unreleased section, so the entry is below for the maintainer to add:

```text
- **The Dark theme was inconsistent across the program** (feature 512): checkboxes showed the accent blue or a
  black strip, fields, lists and group boxes had white or almost invisible frames, Code View and MD View drew black
  submenu arrows, and the internal viewer, File Comparator and Disk Map kept white menu bars. Dark now follows one
  palette with one rule per control kind: one dark checkbox glyph (also in lists and trees), grey field / list /
  group-box / push-button lines that brighten on focus, dark spins and date pickers, dark menu bars and readable
  submenu arrows in every viewer, and DB Viewer, Disk Map, Registry Editor, Undelete and Renamer in the same colours.
  A disabled password field no longer shows its text. Default is unchanged. Limits: menus Windows owns (system
  menus, the popups' outer frame in Code View, MD View and Git Client) and the text selection inside fields keep the
  system look.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The disabled password field showed its text in clear in Dark (severity 2, also on HEAD0). It is masked now, with 3
  saltests checks.
- F-03 segment: the row under a viewer's menu bar stopped before the scrollbar column. It is fixed, with 4 saltests
  checks.
- Round 1 regressions caught by the material:
  - checkbox labels cut;
  - slow list-view checkbox images;
  - the round 3 regression caught in after4.

  All fixed (`fix-log.md`, *Regression hunt*, *Round 3 regression*).
- Probe and gate tooling:
  - the CONTROL and MISSING gates;
  - the truthful capture cross-check and the settle wait;
  - the unpainted-strip retake;
  - the glyph check counting neutral marks (`P512.Light`);
  - the privacy mask.

## New Inbox items (slug - title)

- dark-theme-the-native-popups-of-code-view-md-view-and-git - Dark theme: the native popups of Code View, MD View and Git Client keep a light frame
- dark-theme-list-views-and-trees-select-with-the-accent - Dark theme: list views and trees select with the accent colour and an accent focus frame
- dark-theme-what-should-the-colors-and-internal-viewer-pages - Dark theme: what should the Colors and Internal Viewer pages show as samples (decision)
- dark-theme-db-viewer-s-first-and-last-menu-icons-are-navy-on - Dark theme: DB Viewer's First and Last menu icons are navy on the dark face
- dark-theme-a-disabled-checkbox-label-is-remapped-pixel-by - Dark theme: a disabled checkbox label is remapped pixel by pixel on every paint
- dark-theme-a-checkbox-may-show-the-accent-glyph-after-a - Dark theme: a checkbox may show the accent glyph after a focus or Alt change
- dark-theme-a-disabled-date-picker-s-spin-buttons-keep-the - Dark theme: a disabled date picker's spin buttons keep the enabled look
- dark-theme-a-disabled-combo-box-s-text-keeps-coloured - Dark theme: a disabled combo box's text keeps coloured ClearType fringes
- code-view-and-md-view-do-not-follow-a-live-theme-switch - Code View and MD View do not follow a live theme switch until reopened
- configuration-general-the-allow-only-one-instance-checkbox - Configuration > General: the 'Allow only one instance' checkbox label is cut
- dark-theme-a-printwindow-copy-of-the-viewer-shows-a-light - Dark theme: a PrintWindow copy of the viewer shows a light row under the menu bar
- dark-theme-confirm-delete-keeps-the-white-default-button - Dark theme: Confirm Delete keeps the white default-button ring
- dark-probes-the-blank-gate-misses-partly-painted-popups - Dark probes: the BLANK gate misses partly painted popups
- dark-theme-a-disabled-push-button-s-text-looks-brighter-than - Dark theme: a disabled push button's text looks brighter than disabled labels
- dark-theme-sunken-header-strips-keep-the-dark-etched-edge - Dark theme: sunken header strips keep the dark etched edge
- probe-captures-committed-by-earlier-features-may-show-the - Probe captures committed by earlier features may show the maintainer's screen
