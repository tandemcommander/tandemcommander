---
title: Plug-in interface: give plug-in viewers the Find window text (github 27 point 1)?
type: decision
status: new
severity: 4
area: plugin-api
source: manual
who: person
created: 2026-11-29
updated: 2026-11-29
verified: -
effort: -
feature: -
related: []
depends-on: []
reason: -
---

# Plug-in interface: give plug-in viewers the Find window text (github 27 point 1)?

## Problem

Point 1 of `prohlizec-souboru-vylepseni-hledani` (GitHub issue #27): after *Find Files* with
*Containing* "test", F3 on a found text file opens the **Code Viewer** plug-in, and its F3 should
search "test" at once. The core hands the *Containing* text only to the built-in viewer; no
existing plug-in service exposes it, so point 1 needs an addition to the plug-in interface. The
interface is maintainer-owned (`/tandem-backlog-implement` stop-rules §1, *Plug-in interface*:
`LAST_VERSION_OF_SALAMANDER`, `src/plugins/shared/spl_*.h`), and the item's `## Decisions` holds
no answer, so the autonomous run of 2026-11-29 stopped before specify and blocked the item.

## Evidence

Measured by reading at 5532c13a:

- `CFindDialog::UpdateInternalViewerData` (`src/finddlg1.cpp:2564`) copies *Containing*, Case,
  Whole words, Hex and Regular into `GlobalFindDialog` and pushes the text into `ViewerHistory`,
  only when `Configuration.CopyFindText` is on (default on, `src/dialogs4.cpp:453`) and the text
  fits `FIND_TEXT_LEN` (311); `OnViewFile` then sends `WM_USER_VIEWFILE`, which for `.txt` opens
  the Code Viewer plug-in (trap recorded in 311).
- The Code Viewer's term is per window: `CViewerWindow::FindText[256]`
  (`src/plugins/codeview/viewer.h:48`), cleared in the constructor
  (`src/plugins/codeview/viewer.cpp:396`); `ViewFile` gets only the name, placement, lock and the
  enumeration source (`src/plugins/shared/spl_view.h`).
- The nearest existing service, `CSalamanderGeneralAbstract::GetStdHistoryValues`
  (`src/plugins/shared/spl_gen.h:2804`, core `src/zip.cpp:4264`), knows only `SALHIST_QUICKRENAME`
  ... `SALHIST_CONVERT` (`spl_gen.h:636`) - no viewer find history - and is main-thread only
  (the Code Viewer windows run in their own threads; a value would have to be read in the plug-in's
  `ViewFile`, which runs in the main thread). `GetConfigParameter` has no `SALCFG_` id for it.
- Plug-in interface at HEAD: 109 (`src/plugins/shared/spl_vers.h:388`, feature 428); the ABI is
  append-only (CLAUDE.md *Plugins and shared engines*), a change goes through a contract in
  `specs/NNN-*/contracts/`.

## Expected

The maintainer chooses one option below and records it in the `## Decisions` of
`prohlizec-souboru-vylepseni-hledani` (`BL --input-json - body prohlizec-souboru-vylepseni-hledani
--section Decisions`, `{"append": "- ... (YYYY-MM-DD)"}`), then unblocks it
(`BL unblock prohlizec-souboru-vylepseni-hledani`) and closes this item. Without that decision the
next run stops the same way.

## Notes

Points 2 (the last term kept across Code Viewer windows, optionally across sessions in the
plug-in's own configuration) and 3 (the pre-filled term selected in the Find dialog) need no
interface change; with option C a run implements only them. Point 3 was not measured: the Code
Viewer's dialog sets the text in `WM_INITDIALOG` and returns `TRUE`, and the dialog manager
normally selects an edit that gets the first focus - the implementing run must reproduce it (and
check the built-in viewer's Find dialog too, as the item's *Notes* ask). Whether the Markdown
Viewer joins (`CM_EDIT_FIND`, `src/plugins/mdview/viewer.cpp`) is left to the feature.

## Question

May the run that implements `prohlizec-souboru-vylepseni-hledani` append to the plug-in interface
(interface 110, a contract in `specs/NNN-*/contracts/`) so that a plug-in viewer can read the core's
viewer find state, and in which form?

## Options

- **A - a new method** appended to `CSalamanderGeneralAbstract`, e.g.
  `GetViewerFindState(wchar_t* text, int textSize, DWORD* flags)` (text as UTF-16 or UTF-8 from
  `GlobalFindDialog`, flags Case / Whole words / Hex / Regular; refuses rather than cuts a text that
  does not fit). Interface 110. All three points done; the Code Viewer can map Case and Whole
  words and skip Hex / Regular. Costs: one more method kept forever; a plug-in built for 110 must
  check the version before calling it (older cores do not have it).
- **B - a new shared history id** `SALHIST_VIEWERFIND` for the existing `GetStdHistoryValues`
  (the core's `ViewerHistory`, which the Find window fills when *Copy find text* is on). Smallest
  addition: one define and one `case`; an older core answers FALSE. Costs: text only - no Case /
  Whole words (the item's *Expected* asks for them "where they map"); main thread only, so read in
  `ViewFile`; the history also holds terms searched in the built-in viewer, so a viewer opened from a
  panel would start with them too (arguably wanted for point 2).
- **C - no interface change.** Only points 2 and 3; a Code Viewer opened from the Find window
  starts with the last term searched in any Code Viewer window, not with *Containing*. The issue's
  point 1 stays open (answered in the reply to #27).

## Recommendation

A: it is the one option that gives all of the item's *Expected* (the text and the Case / Whole
words flags) through one explicit, versioned service; B is acceptable if the maintainer prefers
the smallest addition and accepts text-only.

## Log

- 2026-11-29 — created (source manual)
- 2026-11-29 — related item prohlizec-souboru-vylepseni-hledani done in feature 432
