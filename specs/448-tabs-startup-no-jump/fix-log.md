# Fix log - 448 tabs-startup-no-jump

## 2026-12-03 - measurement before the change (negative control)

- Build: Debug x64 of `4f5d1d24`, preserved as `build/pre448/Debug_x64` (exe, pdb, plugins, lang,
  toolbars, convert, utils) so the negative control can be repeated after the change.
- Probe `probe/startup448_probe.ps1` (new): out-of-context WinEvent hook on create / show / hide /
  location change of the program's windows; the queue order is exact. Cases A-L (research R4).
- First trial (A x2, J x2) and the full run: every tabs-on start shows the main window first
  (#195) and creates the strips only after it (#204, #215); in the same step the directory line moves
  from top 0 to 30 and the file list from 23 to 52 - the 30-px strip pushes the panel down after the
  window and both panels were painted. Tabs off: nothing moves. Deterministic: identical numbers in all
  ten repetitions.
- Cause confirmed in the code: `CMainWindow::LoadConfig` calls `SetTabsEnabled` (which creates the
  strip with `ToggleTabStrip`) after `SetWindowPlacement` shows the window, after `UpdateWindow` and
  after both panels were changed to their start-up paths and painted (research R1).

## Probe corrections on the way

- Case L (no configuration) did not start in the first full run: the first start asks for the language
  before the main window exists. `Start-448` now answers dialogs while it waits (OK; "Not now" to the
  question to import Open Salamander's settings - the first try answered "Import now" and ran the
  import wizard into the probe's temporary configuration; the registry was restored identical).
- A child window made visible while its top-level window is still hidden raises no
  `EVENT_OBJECT_SHOW` (seen in case L: two strips created before the main show, no show event).
  The verdict therefore takes "created before the main show and not shown only after it", plus the
  end state "both strips visible" (2 with tabs on, 0 off). The full negative control was re-run with
  the corrected probe.

## Change

- `src/common/saltabs.*`: `SalTabSeedStartLocation` (renamed `SalTabTakeStartLocation` after review 1) - an empty location takes the start-up path only
  when the whole path fits (never cut). `saltests`: 12 checks (288,213 -> 288,225). Mutation check:
  with `>` instead of `>=` (a path one byte too long accepted) `saltests` aborts with exit code 3 (the
  debug runtime catches the overrun of the 8-byte test buffer) - the checks catch it.
- `src/paneltabs.cpp`, `src/fileswnd.h`: `CFilesWindow::CreateTabStripBeforeShow(startPath)` - seeds
  the active tab's empty location, then `ToggleTabStrip` (creates the strip, re-lays out the panel and
  the main window) if the strip does not exist yet.
- `src/mainwnd2.cpp` `LoadConfig`: with `Configuration.PanelTabs` on, both panels call it with their
  saved start-up paths right before the window is shown (`SetWindowPlacement`). The final
  `SetTabsEnabled` stays: the strip exists, so it captures the active tab and only repaints.
- `LoadConfig` is called only once, at start-up (`WinMainBody`), so the new call never runs on a
  visible window.

## Checks

- Debug x64 build: succeeded. `saltests`: 288,225 checks, 0 failed. `tools/check_encoding.py
  --strict`: TOTAL 0.
- First probe run on the new build (`probe/result_after_run1.txt`, before the review fixes): 30 PASS,
  3 not PASS. Every tabs-on start now creates both strips (#167, #177) before the main window is shown
  (#217) and nothing moves after it. The three rows D (saved maximized), E (shortcut maximized) and F
  (minimized, then restored) failed only on the status line (id 951): it is anchored to the panel's
  bottom and its top follows the window's height after a maximize / minimize - a probe criterion error,
  not a jump (the strip, directory line and list keep their tops: `0,0`, `0,30`, `0,52`). The probe
  now judges the tops of the strip, the directory line and the file list only.

## Review

### Review 1 (independent agent, refute-first, code only)

No real defect; the window is still hidden at the new call (one caller of `LoadConfig`, main window
created without `WS_VISIBLE`, the `SetWindowPos` before it has no `SWP_SHOWWINDOW`), no doubled or
missing strips, the final `SetTabsEnabled` only invalidates, layout redone by `SetWindowPlacement`.

- R1-1 (severity 2): the active tab's first title could show its remembered archive / plug-in location
  (the start-up restores only the panel's disk path) and then change to the disk folder; with `-l` /
  `-r` or a rescue path the title changes once (unavoidable before the show). Nothing moves: tab widths
  and the strip height do not depend on titles. **Fixed**: `SalTabSeedStartLocation` became
  `SalTabTakeStartLocation` - the active tab takes the start-up path whenever the whole path fits (the
  capture at the end of `LoadConfig` overwrote the location anyway, so nothing saved changes).
- R1-2 (severity 1): a 196 KB test buffer on the stack in `saltests`. **Fixed**: `static`.
- `saltests`: 288,226 checks, 0 failed (the replacing case added).

### Review 2 (independent agent, refute-first, code only, after the review-1 fixes)

No defect. Replacing the active tab's location early cannot change what is saved: `SavePanelConfig`
calls `CaptureActiveTab` before it writes the tab list, and `GetGeneralPath` writes the location on
every route; `LoadConfig` has no return between the new call and the final `SetTabsEnabled`; every
start-up path change (command line, `ChangePathToDisk`, rescue path) rewrites the active tab through the
path-change hook. The `saltests` checks catch "seed only empty", a cut path and a cut-but-refused path.
Two notes kept as they are (severity 1-2): the "does not fit" branch is unreachable from the caller (the
start-up buffer is `SAL_MAX_PATH_UTF8`, the location `2 * SAL_MAX_PATH_UTF8` - kept as the never-cut
guard); with `-l` / `-r` / `-a` or a cut saved path the first title shows the saved path until the
panel changes (no movement; before the change it showed the remembered location, so not worse).

## Final checks (build with the review-1 fixes)

- Debug x64 build: succeeded. `saltests`: 288,226 checks, 0 failed. `tools/check_encoding.py --strict`:
  TOTAL 0.
- Probe, corrected criterion, both builds in one sitting:
  - `probe/result_before.txt` (negative control, `build/pre448`): **14 PASS, 19 not PASS** - every
    tabs-on start A1-A10, B, C, D, E, F, G, H, I, K fails (strips created after the main window, the
    strip, directory line and list tops move by 30 px); tabs off J1-J10, the toggle K and the first
    start L pass; the saved tabs (A1, B) pass.
  - `probe/result_after.txt`: **33 PASS, 0 not PASS** - every tabs-on start creates both strips before
    the main window is shown and no top moves afterwards (A1-A10 identical: strips #167/#177, main
    #217); maximized / minimized starts change only widths and the bottom-anchored status line; the
    saved tabs after a start are the seeded ones (A1) and the command-line paths replace the active
    tabs (B); tabs off never create a strip; the run-time toggle removes and restores both strips.
  - Registry restored identical (SHA-256 `F485F2A2...31C6`) after each run.
- Not drivable on the hidden desktop (owed to a person): another display scaling (the strip's height
  comes from the same `SalTabStripHeight` before and after); the Release build by eye (SC-006); the
  portable edition runs the same `LoadConfig` code path (no separate build was probed).
