# Closing report - 432-viewer-find-state
Backlog item: prohlizec-souboru-vylepseni-hledani - Code Viewer search: reuse the Find window text and last term, select it
Outcome: closed

## What changed

- **Plug-in interface 110** (maintainer decision 1): `GetViewerFindStateW` / `SetViewerFindStateW`
  appended at the end of `CSalamanderGeneralAbstract`, `SALVIEWERFIND_*` constants, contract
  `contracts/plugin-api-110.md`, `spl_vers.h` history, `LAST_VERSION_OF_SALAMANDER 110`
  (`REQUIRE_...` "first shipped after version 0.4.0" - `release.py` rewrites it on the release day).
- **One shared viewer find state** (decision 2): the Code Viewer reads the core's `GlobalFindDialog`
  in `ViewFile` for each new window (the Find window's *Containing* with Case / Whole words when
  *Copy find text* is on, else the term searched last in either viewer, also after a restart via
  `VIEWER_FINDTEXT_REG`; Hex / Regular states not taken) and writes its term after every search
  (Hex / Regular off, the direction kept, the term first in `ViewerHistory` - decision 4). The plug-in
  keeps no store of its own.
- **Any thread, one guard, never cut** (decision 3): `ViewerFindStateCS` at every core access of
  `GlobalFindDialog` and `ViewerHistory` (Find window, built-in viewer, configuration save / load,
  history clear and import, the two methods), never across a message box; read and write refuse a
  term that does not fit.
- The built-in viewer stores a term confirmed in its Find dialog at once and no longer writes its
  copy back when its window closes (reviews 1 and 2; spec FR-005a).
- The Code Viewer keeps its term whole (`std::wstring`, the edit's limit lifted; it read 255 units
  before) and opens its Find dialog with the term selected (explicit `EM_SETSEL`, also posted).
- Pure rules `src/common/salviewerfind.h` (header-only) with `saltests` `TestViewerFind432`.
- Docs: `architecture/06-plugin-architecture.md`, `CLAUDE.md` interface line, manual
  (`configuration_intvw.htm`, `viewer_finding.htm`), `PRIVACY.md` (the Code Viewer's saved search
  text, review 1 MUST).

## Measurements (before / after, commands)

The maintainer's own instance was running, so the probe ran on a copy of the portable build
(`-Portable`, settings seeded from a registry export, the registry only compared - unchanged in every
run):

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\432-viewer-find-state\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\432-viewer-find-state\probe\cvfind432_probe.ps1 -Exe build\tandemcommander\Debug_x64_portable\tandemcommander.exe -Label after -Portable"
```

- Before (`result_before.txt`, unchanged build): PASS 5, FAIL 8 - points 1 and 2 present, the
  255-unit cut reproduced (LONGCV); point 3 did **not** reproduce with the posted command (SELECT,
  BSELECT pass: the dialog manager selects the text).
- Review 1's negative control (worktree at 839d4ad0, the current probe): PASS 6, FAIL 8.
- Review 2's negative control (the new probe against the review-1 build): STALE FAIL
  (`result_negative_review2.txt`, 15 / 1).
- After (`result_after.txt`): **PASS 16, FAIL 0, NOT DRIVEN 0**.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` → `TOTAL: 0 finding(s)`.
- `.\build.cmd` and `.\build.cmd portable` → `BUILD SUCCEEDED` (every plug-in rebuilt for 110). No
  UI string or dialog changed - no `.slt` refresh.
- `saltests.exe` → `saltests: 287754 checks, 0 failed`.
- Probe `cvfind432_probe.ps1 -Portable` → 16 PASS / 0 FAIL.
- clang-format: the touched files have no more drift than on `main`.

## Reviews (findings and what was done)

- Review 1: MUST `PRIVACY.md` did not name the Code Viewer's saved term → fixed; SHOULD point 3 has
  no failing test → accepted, real-keyboard check on the release checklist; SHOULD an open built-in
  viewer's term not shared → fixed (store at Find OK, row BOPEN); NOTEs (contract file name, help
  wording) fixed, two accepted.
- Review 2: no MUST; SHOULD a closing built-in viewer wrote back a term it had only read → the
  close-time write dropped (row STALE, negative control FAIL); NOTEs (comments, contract,
  architecture, data model) updated.

## Owed to a person (the lines added to the release checklist)

- 1 line in `manual-checks-owed-before-the-next-release`: Ctrl+F with a real keyboard in the Code
  Viewer selects the pre-filled term; F3 from a Find Files result highlights *Containing* at once
  (Default and Dark theme).
- Answer and close GitHub issue #27 (draft in `specs/432-viewer-find-state/reply.md`).
- Add the CHANGELOG entry below (the tree has no `## [Unreleased]` section).
- Close the answered decision item `plug-in-interface-give-plug-in-viewers-the-find-window-text`
  (its *Expected*: the maintainer closes it once the decision is recorded - another item, not this
  run's to change).
- Look over the one-phrase `PRIVACY.md` change ("in the built-in viewer or the Code Viewer"), made
  because the decision's storage reaches the claim.

CHANGELOG entry:

```text
- **The Code Viewer forgot its search term and did not take the Find window's text** (feature 432,
  GitHub #27). A Code Viewer window now starts with the *Containing* text of *Find Files* when it
  is opened from the results (with *Case sensitive* and *Whole words*; option *Set Find in the
  Internal Viewer to search grepped text*), else with the text searched last in the Code Viewer or
  the internal viewer - also after a restart - so F3 searches at once. Ctrl+F opens the Find dialog
  with that text selected. A term is never cut: one longer than 255 characters was searched cut;
  one longer than 200 UTF-8 bytes is now searched whole but not remembered. Plug-in interface 110
  (`GetViewerFindStateW` / `SetViewerFindStateW`). The Markdown Viewer keeps its own search per
  window.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The Code Viewer's Find dialog read at most 255 UTF-16 units and searched a cut term (severity 4) -
  LONGCV FAIL → PASS.
- `GlobalFindDialog` / `ViewerHistory` read and changed across threads without a guard (severity 3) -
  all accesses guarded.
- A closing built-in viewer overwrote the shared term with the one it had only read (found by
  review 2, severity 4) - STALE FAIL → PASS.

## New Inbox items (slug - title)

None.
