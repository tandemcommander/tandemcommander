# Closing report - 454-panel-tree-view
Backlog item: - (the maintainer's own request in the session: a panel view "Tree" on Alt+1, Spec Kit run with clarify)
Outcome: closed

## What changed

- A new panel view **Tree** (Alt+1; the views lists of the Left / Right menus, the Views button,
  Alt + wheel): the panel's folder as an expandable tree like an IDE's project explorer. Right / Left /
  Enter / the chevron expand and collapse; Alt+Shift+Right expands with all subfolders up to a limit
  (Esc stops); Alt+Shift+Left collapses below. Indentation 4 characters per level with guides.
- Configuration > *Tree View*: indent 1-12, guides, remember expansion, expansion limit
  100-100,000, exclusion masks and *show excluded*.
- The shown folder is the tree's root: *Set as Tree Root* / Ctrl+PgDn re-roots; Backspace /
  Ctrl+PgUp on a top-level row goes one level up with the old root expanded and focused; a path inside
  the root (Change Directory, hot paths, history, Find's Focus, the directory line) is revealed, a path
  outside re-roots.
- **An empty folder has no chevron from the first paint** (the maintainer's report of 2026-12-06):
  collapsed folders on a local volume are looked into in 50 ms slices on a timer, the shown rows first
  and before the paint; the folders found empty on screen are looked at again every second (one full of
  hidden items every 5 s); a slow or failing drive is not looked into for 1, 2, 4 ... 16 minutes; a
  folder read only in part off the screen is read whole on the screen; one that cannot be told keeps
  its chevron (the old rule). A share or CD learns it when the folder is opened.
- Every command works on the items shown, in their own folder (copy, move, delete, rename,
  attributes, pack, context menu, clipboard, drag and drop; F7 / Shift+F4 in the focused folder); a
  selection stays in one folder; quick search covers the expanded folders; the snooper watches the
  root's subtree; each panel and tab remembers the expansion and focus of its last 10 roots.
- Archives and plug-in file systems show Detailed and return to the tree on the disk.
- Help pages, CHANGELOG entry under *Unreleased*, the 8 enabled languages refreshed.
- Fixed on the way (not the tree's own): an icon-reader crash after feature 059's sync-root query; a
  handle leaked by every `CfGetSyncRootInfoByPath` call (answers cached, `salsyncrootcache.h`); Find's
  Focus on a twin folder's file; the Debug HANDLES table growing with stock objects at every paint.

Design and traps: `specs/FEATURE-HISTORY.md` entry `454-panel-tree-view`.

## Measurements (before / after, commands)

- Measured before the empty-folder look (fix-log *The maintainer's report*): a flat
  `FindFirstChangeNotification` does not see a file created in a subfolder, and a folder's LastWrite in
  its parent's listing is updated lazily - so only looking into a folder tells whether it is empty.
- Probe `probe/tree454_probe.ps1` rows R76-R80 (empty folders): an empty folder without a chevron
  from the first paint, one with only hidden or excluded names too, a file created from outside brings
  the chevron back within about a second, a deleted and re-created folder is looked at anew; the
  negative control of R80 (prune disabled) FAILs as it should.
- The refresh cost on a share (5,000 expanded folders, ~15 s per refresh) is bounded by the tree's
  refresh pause; the cure is the new Inbox item below.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- Debug build -> BUILD SUCCEEDED; `build.cmd full` -> BUILD SUCCEEDED; `python -m translate.slt
  --verify` -> 306 files, round-trip byte-exact.
- saltests -> `329229 checks, 0 failed` (incl. the property-based `TestTreeView454Props`).
- Full suite on the round-34 build: probe 81 PASS, model walk 6/6, live walk 4/4, twin identities 17
  PASS / 1 NOT DRIVEN, both panels (G2) 51 PASS; registry restored identical each time.
- Round-44 build: walk 5/6 (seed 3 hit the harness's sent key, see *Reviews*), live 4/4, G2 51 PASS,
  R76-R80 5 PASS.
- Final build (rounds 45-47): walk 6/6 (keys posted), live 4/4, G2 51 PASS, R76-R80 5 PASS;
  `build.cmd full` BUILD SUCCEEDED, `translate.slt --verify` 306 files byte-exact (fix-log *Final
  verification*).

## Reviews (findings and what was done)

48 refute-first review rounds and four independent test agents (G1-G4); details per round in
`fix-log.md`. Rounds 1-25 shaped the tree itself (watch and refresh, file operations, twins, the root
memory, waits and Esc, the refresh pause); rounds 26-48 the empty-folder look (slices, rechecks, slow
drives, heavy folders, capped reads). Every finding of severity 5 or less up to round 47 was fixed with
a test or a probe row; round 48 found nothing above severity 1 and, by the maintainer's rule of
2026-12-06, its three low findings went to the Inbox instead. The model walk on the round-44 build met
a sent key handled inside a refresh's nested wait (a harness hazard, already known from G2 for the
other operations): the walk now posts its keys as a real keyboard does.

## Owed to a person (the lines added to the release checklist)

28 lines added to `manual-checks-owed-before-the-next-release` (all marked *feature 454*): a real
keyboard and mouse (expand / collapse, selection, drag and drop, clipboard), the Configuration page
and the menus in every enabled language, display scaling and High Contrast, a USB disk reported as
fixed, the settings import, a busy folder, the Recycle Bin by masks, plug-ins, FTP / UNC roots, long
reads and Esc, OneDrive, timings SC-001 / SC-002 / SC-006 on a release build, WebDAV, Romanian menu
keys, the empty folders on a local disk and on a share.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

All review and test-agent findings of rounds 1-47 (fix-log), and the four not the tree's own listed
under *What changed*.

## New Inbox items (slug - title)

- `tree-view-refresh-only-the-expanded-folder-that-changed` - Tree view: refresh only the expanded
  folder that changed (severity 6).
- `tree-view-leftovers-of-the-empty-folder-look-after-review` - Tree view: leftovers of the
  empty-folder look after review round 48 (severity 2).
