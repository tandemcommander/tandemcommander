# Closing report - 452-git-client-new-tab-panel
Backlog item: - (started by the maintainer's `/speckit-specify`, no backlog item)
Outcome: closed

## What changed

- `src/plugins/gitclient/gcframe.h` / `gcframe.cpp`: the *New Tab* page - a state of the frame
  (`CGcNewTabPage`: exists, position in the strip, serial, folder, the tab it was opened from),
  not a tab object; `ShowPage`, `ClosePage`, `DropPage`, `ActivateStrip`; "+", Ctrl+T and *File >
  New Tab* show it (one page at most); a choice made on the page replaces it, a menu or key route
  adds a tab (Q2 B); "not a repository" shows the page for the folder instead of a box, also
  for Ctrl+Shift+G from a panel (held while a box or menu is open, `HeldNotRepo`); Esc, Ctrl+W,
  the tab's x close it, Ctrl+Tab goes over it; the page is never restored with the session's tabs.
- `src/plugins/gitclient/gcchrome.cpp` (`CGcWelcome`): the start panel is the page's content -
  the page's heading and hint, the folder line with *Create* focused and subtitles that start from
  the folder (Q3 A), "open in a tab" on an open repository's row, *Remove from List* (context menu,
  Menu key / Shift+F10, Delete; refused for an open repository - Q5 A), Home / End, the window
  text for screen readers (the focused row, the heading, the folder line, `EVENT_OBJECT_NAMECHANGE`),
  tooltips only for shortened rows, a click needs press and release on one row. Menus: a submenu
  whose commands are all unavailable is grayed (not *Recent Repositories*, filled when it opens);
  a context menu's own items and the window menu (Alt+Space) keep their state.
- `src/plugins/gitclient/gcwidgets.cpp`: the strip shows the page (no icon); a middle / right click
  acts on one tab.
- `src/plugins/gitclient/gcdialogs.cpp`: Open / Clone / Create start from the page's folder and
  place their result by the page's serial; an already open repository is activated, not added
  again (`GcActivateOpenTab`); creating a repository in or above the page's folder clears its
  folder line.
- Help removed: *Help > Git Client Help*, F1, `HelpForMenuItem` (FALSE), the strings
  `IDS_M_HELPCONTENTS`, `IDS_L_HELPMISSING`, `IDS_G_INITHERE`, `IDS_G_OPENOTHER` (the old box);
  command ids `CM_HELP` / `CM_HELPF1` reserved, never renumbered.
- `src/common/salgitpage.h` (new, header-only) + `src/saltests/git452_tests.inc`: the strip
  mapping, placement by the page's serial, the close target, focus after a removal.
- Strings (`gitclient.rh2`, `lang/lang.rc2`): 7 new; 8 languages merged and read back, 31 pins
  (`translations/ui-overrides.json`, `gitclient._feature_452`).
- `CHANGELOG.md` (*Unreleased*). `PRIVACY.md` unchanged - no network communication, nothing new
  stored (removing a recent entry deletes the plug-in's own existing values).

Maintainer decisions followed: the page is its own tab (Q1); B - menu / key routes add a tab, a
choice on the page replaces it, Ctrl+Shift+G in a non-repository folder shows the page (and the
box is replaced everywhere, Q4 A); A - the page names the folder and Create / Open / Clone start
from it (Q3); A - recent entries can be removed (Q5).

## Measurements (before / after, commands)

`tools\run_on_hidden_desktop.ps1 ... probe\probe452.ps1 -Exe <exe> -Theme light|dark` (fixture
`C:\tc452_probe`, private Git Client configuration, the saved tabs neutralised):

| | Before (build of `main`) | After |
|---|---|---|
| probe 452, Light | 30 FAIL, 4 PASS - `result_before_light.txt` (34 rows then) | 0 FAIL: 35 PASS, 4 NOT DRIVEN - `result_light.txt` |
| probe 452, Dark | - | 0 FAIL: 35 PASS, 4 NOT DRIVEN - `result_dark.txt` |
| F1 alone (`-F1Only`) | 1 FAIL (the "help file is not installed" box) - `result_before_f1.txt` | PASS (row F1 of the full run) |
| inventory (`probe/inventory.py`) | 17 failures - `inventory_before.md` | 0 failures: 141 commands, 54 shortcuts, 4 hints - `inventory.md` |
| 449 probes I1-I4, 451 probe | green | 0 FAIL (`regress_449_i*.txt`, `regress_451_light.txt`) |
| RECENT-EMPTY-MENU (round 3) | 1 FAIL on the build without round 2's Recent fix - `result_neg_recentmenu.txt` | PASS |
| 449 I1 HISTORY-TIME (Debug) | 876 / 937 ms | 880 / 909 ms (`timing_449_i1_*.txt`; an earlier 1011 ms was a cold cache) |

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` - TOTAL: 0 finding(s)
- `build.cmd full` - BUILD SUCCEEDED, 22 modules x 8 languages, 0 compiler warnings
- `saltests` - 289,012 checks, 0 failed (451: 288,958)
- `python -m translate.slt --verify` - 306 files, round-trip byte-exact
- probes: see above; NOT DRIVEN rows (the real mouse, the main window's help mode, Narrator,
  150 % / High Contrast) are person checks

## Reviews (findings and what was done)

Round 1: a refute-first code review (10 findings, highest sev 5 - *Remove from List* could remove
another entry when the list was rebuilt under the menu; all fixed) and a UX / UI review with
screenshots (14 findings, highest sev 5 - the page was not readable by a screen reader; 13 fixed,
the question before *Remove from List* declined: the spec decided no question, its *Assumptions*
line corrected to name everything that is forgotten). Round 2, refute-first on round 1's fixes:
7 findings, highest sev 3 (a stale *Recent Repositories* submenu grayed for good; a row ran on a
release without a press), all fixed. Round 3, refute-first on round 2's fixes: 5 findings,
highest sev 4 (pre-existing, more common with the page: the window menu - Alt+Space - was walked
and grayed, Close included), all fixed; the new probe row RECENT-EMPTY-MENU fails on the build
with round 2's Recent fix taken out (`result_neg_recentmenu.txt`). Details: `fix-log.md`
(*Review*).

## Owed to a person (the lines added to the release checklist)

`manual-checks-owed-before-the-next-release`, lines (feature 452): the page with the real mouse;
a double click on the title bar / a drag over the rows runs nothing; the main window's help mode
(Shift+F1) on the Git Client's item; Narrator on the page; 150 % and High Contrast; the glossary
of the new strings in the 8 languages.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- severity 4: the progress strip could not be closed in a Git window without a repository (449 /
  451) - its commands moved before the repository check.
- severity 3: *Remove from List* enabled for an open repository by the frame's menu walk (new
  code) - fixed in `CmdEnabled`.
- severity 2: the commit options' *skip hooks* item was enabled again by the frame's menu walk for
  an untrusted repository (449) - a context menu's own items keep their state.
- severity 2: the focus stayed on the hidden start panel after the page was replaced.
- severity 4: the window menu (Alt+Space) was grayed - Close, Move, Size - in a Git window
  without a repository (449; now on every New Tab page): the frame's menu walk no longer touches it.

Environment: the user profile folder is itself a Git working tree (`%USERPROFILE%\.git`), so
every fixture under `%TEMP%` is inside a repository; the probe uses `C:\tc452_probe` and removes
it. Reported to the maintainer; their repository was not touched.

## New Inbox items (slug - title)

None.
