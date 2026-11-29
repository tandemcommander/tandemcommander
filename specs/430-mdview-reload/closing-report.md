# Closing report - 430-mdview-reload
Backlog item: prohlizec-markdown-refresh - Markdown Viewer: reload the file (F5, auto refresh), keep the scroll position
Outcome: closed

## What changed

- **View > Refresh (F5)** reads the open file again (the read of the first open, `ReadSource`)
  and keeps the window's modes; an unreadable file gives one box (the path, the system's reason)
  and the last content stays.
- **Automatic refresh**: *View > Automatic Refresh* (checked) and a checkbox in the plug-in's
  *Configuration*, one global setting `AutoRefresh` (REG_DWORD, off by default; missing or another
  type -> off), applied at once to every viewer window. A window watches its file's folder
  (overlapped `ReadDirectoryChangesW`, filtered to the file's long and 8.3 name), reloads 300 ms
  after the last notification, retries an unreadable file 3 times 300 ms apart, then reports it
  once; an unchanged text is not rebuilt; a save by rename is caught; the watch is released for a
  drive's safe removal.
- **The scroll offset is kept** across every rebuild of the page (F5, automatic, scheme, Follow
  System Theme, View Source, Remote Images, Page Width, a find term without a match; a find term
  with a match still jumps to it): `scrollY` read before, set after the latest completed
  navigation, clamped by the new page.
- Shared host (`src/common/webhost/`): `ExecuteScript`, `OnNavigationCompleted(latest, success)`
  ("latest" by the navigation's address), `MoveFocus` at a completed navigation only while the
  viewer is the foreground window. Contract `contracts/webhost-script.md`; architecture 11 §2.3.
- Pure rules `src/common/salviewrefresh.h` + saltests `TestViewRefresh430`.
- Translations: 5 new entries x 8 languages; 23 pins (7 for the new texts, 16 for four existing
  texts that were informal in de / fr / nl / es).

## Measurements (before / after, commands)

- Before (main fa700a08, by reading): no F5, no reload command, no watch; every rebuild opened the
  page at the top. Probe `reload430_probe` on the 0.4.0 Release build (HEAD's mdview): PASS 5 /
  FAIL 16 (`probe/result_before_rows.txt`; the pixel negative control: SCHEME / RAPID 112,212
  pixels changed - the page back at the top).
- After (Debug, branch HEAD): `probe/result_after_rows.txt` - **PASS 26, FAIL 0, NOT DRIVEN 1**
  (PAGEF5). F5 / SCHEME / RAPID / SOURCE / WIDTH / FOLLOWSYS / REMOTEIMG / AUTO 3000 -> 3000 px
  with 0 pixels changed; AUTO reload ~320-350 ms after the write; BURST 10 notifications -> 1
  reload; LOCKED 2 failed tries then the reload, no box; GONE 4 tries, one box after ~1.3 s;
  CLAMP 3000 -> 1470; TWO-WIN; CFG `AutoRefresh = 0x1`; PERSIST after a restart.
- LOADRACE (review 1): offset lost 14 of 40 before the fix (`result_race_before_rows.txt`), 0
  after.
- Command: `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\430-mdview-reload\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\430-mdview-reload\probe\reload430_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after -OutFile specs\430-mdview-reload\probe\result_after_rows.txt"`.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s).
- `.\build.cmd full` -> BUILD SUCCEEDED (189 language modules); `.\build.cmd` after the review
  fixes -> BUILD SUCCEEDED.
- `saltests: 287684 checks, 0 failed` (negative control: two rules broken -> 8 failed).
- `python -m translate.slt --verify` -> round-trip byte-exact for every file (298).
- Probes: reload430 26 / 0 / 1; regressions cvtab262 16 / 0, copy408 19 / 0 / 1 (as recorded by
  408), dpi424 7 / 0; `probe/dirhandle430.ps1` (what the folder handle blocks).

## Reviews (findings and what was done)

- Review 1: MUST - a rebuild during a load lost the offset ("latest" by event order) -> by
  address (`SalSameDocumentAddress`), LOADRACE 14 -> 0. SHOULD - F5 inside the page not driven ->
  rows PAGEF5 (NOT DRIVEN, its F9 control does nothing either) and FRAMEF5 (PASS). NOTEs - rows
  for the other rebuilds added; stale comments fixed; drive removal releases the watch; the
  parent-rename limit measured and accepted; the unattended-close box and the silent watch stop
  accepted / documented.
- Review 2: no MUST. SHOULD - a background reload could take the keyboard focus -> `MoveFocus`
  only for the foreground viewer. NOTEs - the save-by-rename limit (documented), the stale
  Configuration checkbox (fixed).

## Owed to a person (the lines added to the release checklist)

4 checks added to `manual-checks-owed-before-the-next-release` (feature 430): the real wheel +
F5 inside the page + scheme / View Source / Page Width; live preview with an editor in the
foreground (focus stays there); Safely Remove of a USB stick with the watch on; the Configuration
dialog in Czech and German.

Also the maintainer's:
- close the item `markdown-viewer-a-scheme-width-or-view-source-change-shows` - covered by this
  feature (the item's *Decisions* and *Notes*; a run never changes another item, SKILL §0.4);
- answer and close GitHub issue #35 (draft in `specs/430-mdview-reload/reply.md`);
- add the CHANGELOG entry below (the file has no `## [Unreleased]` section).

CHANGELOG entry (for the next release's section):

```text
- **The Markdown Viewer can read the file again - by F5 or by itself - and keeps the reading place** (feature 430, GitHub #35).
  - **Before:** the viewer showed a file as it was when it was opened; to see what an editor or an AI agent had added, the viewer had to be closed and the file opened again, and every change of the color scheme, the page width, View Source or the other view options showed the document from the top.
  - **Now:** *View > Refresh* (F5) reads the file again. *View > Automatic Refresh* (also in the plug-in's *Configuration*; off by default, one setting for all viewer windows) reloads every open viewer by itself shortly after its file changes on disk - a burst of writes gives one reload, a file being saved is tried again before an error is shown. Every reload and every rebuild of the page keeps the page scrolled where it was; text added at the end does not move the view.
  - **Limitation:** while Automatic Refresh watches a file, the folder's parent cannot be renamed; an editor that saves by renaming a temporary file over the open file can rarely meet the moment of a reload and fail (saving again works); the Code Viewer has no refresh yet.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The informal register in four existing mdview texts (48, 50, 53, 2202) in de / fr / nl / es -
  pinned to the formal corpus register (severity 3).
- The Configuration checkbox and the drive removal (review findings within the item, above).

## New Inbox items (slug - title)

None.
