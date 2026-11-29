---
title: Code Viewer search: reuse the Find window text and last term, select it
type: feature
status: in-progress
severity: 4
area: other-plugins
source: github#27
who: agent
created: 2026-11-29
updated: 2026-11-29
verified: 2026-11-29 e78aaeb9
effort: M
feature: 432
related: []
depends-on: []
reason: -
---

# Code Viewer search: reuse the Find window text and last term, select it

## Problem

A user who searches files for a text and views the results has to type or paste the text again
in every viewer window. The reporter asks for three things in the viewer's search:

1. **Take the Find window's text.** After *Find Files* with *Containing* "test", F3 on a found
   file opens the viewer; the next F3 should search "test" at once.
2. **Remember the last term.** A viewer opened later from an ordinary panel should start with
   the term searched last, so that several files can be checked for one string quickly.
3. **Select the pre-filled term.** Ctrl+F opens the find dialog with the previous term not
   selected; the user has to delete it before typing or pasting a new one.

## Evidence

GitHub issue #27 (https://github.com/tandemcommander/tandemcommander/issues/27), two
screenshots; version not stated (opened 2026-11-10, 0.3.0 was current). At a8f3c7fc, by reading:

- F3 on a text file opens the **Code Viewer** plug-in, not the built-in viewer (trap recorded
  in 311). Its term is per window: `CViewerWindow::FindText[256]` (`src/plugins/codeview/viewer.h:48`)
  is cleared in the window's constructor (`src/plugins/codeview/viewer.cpp:396`), so nothing
  survives to the next window and nothing comes from the Find window (points 1 and 2).
- `FindDlgProc` (`src/plugins/codeview/viewer.cpp:303`) fills `IDC_FIND_TEXT` with
  `SetDlgItemTextW` in `WM_INITDIALOG` and sets no selection; whether the dialog manager selects
  it was not measured (point 3).
- The built-in viewer already does points 1 and 2: `CFindDialog::UpdateInternalViewerData`
  (`src/finddlg1.cpp:2564`) copies *Containing* into `GlobalFindDialog` when
  `Configuration.CopyFindText` is on, and `GlobalFindDialog` (`src/viewer.h:456`) initialises
  every new viewer window.

## Expected

In the Code Viewer:

- A window opened from the Find window (with *Copy find text* on) starts with the Find window's *Containing* text and its Case / Whole words, so F3 searches it at once.
- A window opened from a panel starts with the term searched last in any viewer of the session, the built-in viewer or the Code Viewer. A Code Viewer search updates the core's state, so the built-in viewer's next search starts with it too.
- After a restart, the term saved by the core (`VIEWER_FINDTEXT_REG`) is offered again.
- Ctrl+F opens the dialog with the pre-filled term fully selected, so typing or pasting replaces it.
- A term longer than the buffer is refused, never cut.

The new interface methods have `saltests` checks or a contract test, including the refusal of a text that does not fit. A hidden-desktop probe checks each of the three points: F3 in a fresh window opened from Find highlights the *Containing* term; a window opened from a panel starts with the last term; the dialog's `EM_GETSEL` covers the whole text.

## Decisions

- Point 1 is done through an addition to the plug-in interface (option A of `plug-in-interface-give-plug-in-viewers-the-find-window-text`): a pair of methods appended to `CSalamanderGeneralAbstract` reads and writes the core's viewer find state (`GlobalFindDialog`: the text, Case sensitive, Whole words; Hex and Regular are reported on read). It ships in the next interface version (110 unless another feature took it first) with a contract in `specs/NNN-*/contracts/` and a `spl_vers.h` history entry. Reason: it is the only option that delivers all three points with the Case / Whole words flags, through one explicit, versioned service (2026-11-29)
- The core's viewer find state is the one shared state of the built-in viewer and the Code Viewer. The Code Viewer reads it for each new window (in `ViewFile`) and writes its term and flags back after every search; the plug-in keeps no last-term store of its own, and persistence across sessions is the core's existing `VIEWER_FINDTEXT_REG`. Reason: point 2 then follows without a precedence rule between two copies, and the term carries over between both viewers (2026-11-29)
- Both methods may be called from any thread: the core guards the find state with a critical section, and every core access to `GlobalFindDialog` takes it, including the built-in viewer's existing write (`src/viewer3.cpp:3695`). A text that does not fit the caller's buffer, or the core's on write, is refused, never cut (rule 097). The Code Viewer ignores a state read in Hex or Regular mode and keeps the term it has. Reason: Code Viewer windows run in their own threads, and a cut term would search for something else (2026-11-29)
- The core's write method also adds the written term to `ViewerHistory`, the history list of the built-in viewer's Find dialog, the same way `CFindDialog::UpdateInternalViewerData` does (`src/finddlg1.cpp:2582`). The interface gets no separate history method. Reason: a term searched in either viewer behaves the same, and it costs one call inside the write method (2026-11-29)

## Notes

Severity 4: importance of a usual request - each search works, but repeating a term across files
costs a copy and paste every time; one reporter; GitHub labels: enhancement, ai backlog.
Not verified which viewer the reporter used: if it was the built-in viewer, points 1-2 may
already work (with the *Copy find text* option) and only point 3 needs checking there - reproduce
on the build first. Point 1 needs a way to hand the Find window's text to a plug-in viewer (the
core copies it only into the built-in viewer); the plug-in ABI is append-only (contract in
`specs/NNN-*/contracts/`). The Markdown Viewer has the same per-window find
(`CM_EDIT_FIND`, `src/plugins/mdview/viewer.cpp:98`) - decide in the feature whether it joins.
By reading: `FindDlgProc` reads the term with `GetDlgItemTextW(..., 256)`, which cuts a longer
term (possibly inside a surrogate pair) - the "never cut" rule (097) applies to the new code.

## Log

- 2026-11-29 — created (source github#27)
- 2026-11-29 — fields set from the issue text and labels
- 2026-11-29 — moved to Next position 2
- 2026-11-29 — blocked: needs a maintainer decision: point 1 needs an addition to the plug-in interface - see plug-in-interface-give-plug-in-viewers-the-find-window-text
- 2026-11-29 — planning conversation: The maintainer's answers: option A, read and write
- 2026-11-29 — planning conversation: Expected follows the shared-state decision: persistence through the core, not the plug-in configuration
- 2026-11-29 — planning conversation: The maintainer's answer: Code Viewer searches go into ViewerHistory too
- 2026-11-29 — unblocked
- 2026-11-29 — verified at e78aaeb9: still present at e78aaeb9 by reading: CViewerWindow ctor clears FindText, ViewFile gets no find state; point 3 measured by the feature probe before the change
- 2026-11-29 — run started, feature 432
