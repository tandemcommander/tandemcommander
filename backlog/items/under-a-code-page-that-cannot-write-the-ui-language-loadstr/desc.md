---
title: Under a code page that cannot write the UI language, LoadStr texts lose their letters
type: bug
status: in-progress
severity: 3
area: encoding
source: measure:464
who: agent
created: 2026-12-11
updated: 2026-12-24
verified: 2026-12-24 9c86ff311
effort: L
feature: 546
related: []
depends-on: []
reason: -
---

# Under a code page that cannot write the UI language, LoadStr texts lose their letters

## Problem

`LoadStr` returns the language module's text in the process ANSI code page (`LoadStringA`). When that code page cannot write the language - the Czech module on a Windows with ANSI code page 1252, for example - Windows replaces the letters by best fit: `Změnit` shows as `Zmenit`, `Přejít` as `Prejit`. Texts stay readable but lose their diacritics wherever a `LoadStr` text reaches the screen (status lines, messages assembled with `sprintf`, list texts, ...).

The texts of the plug-ins have the same fault: a plug-in's `LoadStr` calls the core's service `SalamanderGeneral->LoadStr`, which returns code-page text.

## Evidence

Measured in feature 464 in Windows Sandbox with ACP 1252 after a restart (`specs/464-shell-menu-utf8-labels/probe/sbx464.ps1`, state L), both 0.5.0 and the 464 build: the main-menu popups showed `Zmenit jednotku`, `Prejit`, `Seradit podle`. Feature 464 moved the menus to `LoadStrU8` (the menu-template loader in `src/menu2.cpp` and every `mii.String = LoadStr(` of the core), so menus are whole now; the remaining `LoadStr` sinks are not. Dialog templates are not affected (their resources are UTF-16).

Counted at c72f1da87 (`LoadStr(`; declarations included, so an upper bound): about 1,420 in the core and 2,180 in the 21 plug-ins that are `on` in `plugins.cfg` -
ftp 652, zip 295, tar 197, pictview 170, regedt 104, sftp 92, renamer 85, 7zip 82, filecomp 80, undelete 73, checksum 64, codeview 57, uniso 46, uncab 45,
dbviewer 44, mdview 43, peviewer 18, diskmap 14, gitclient 10, folders 9, portables 0 (it loads its texts another way: `fx.cpp`, `fxfs.cpp`). Many already use `LoadStrU8` (ftp
259, tar 100, sftp 58). How many of the remaining ones reach the screen with lost letters is not measured. Other loaders exist (`LoadString` in diskmap and pictview).

## Expected

A Czech (or any) language module shows its letters on a Windows whose ANSI code page cannot write them: the UTF-8 sinks take `LoadStrU8`, the wide ones `LoadStrW` (CLAUDE.md *Text and names*), sink by sink. A probe in the sandbox's 1252 state compares the main window, the dialogs and the messages against the 1250 state.

The same holds for every plug-in that is `on` in `plugins.cfg`: its dialogs, messages, menus, lists, columns, progress and status texts keep their letters.

- Every place that loads a text is listed and judged by where the text goes; a text that is compared, stored or handed to an older interface is not changed blindly.
- Tested in the sandbox with ANSI code page 1252 and 1250, before and after, in the core and in each of the 21 plug-ins: what the user sees is compared by its
  text, not only by a picture. Languages with letters outside 1252 and 1250 are part of it, as are file names with accented and Japanese letters inside messages.
- Texts put together from a program text and a file name keep both right, and none is cut inside a letter.
- A check that runs with the build refuses a new code-page text that goes to the screen in the core and in these plug-ins, with a marked exception where one must stay.

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants the item finished whole (2026-12-23)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, each different and recorded in `fix-log.md`, and ten review rounds with MUST findings (a stop for no progress only when three reviews in a row repeat the same MUST finding unchanged) - more rounds of testing are allowed so that the item closes successfully (2026-12-23)
- The plug-ins that are switched on in the build (`plugins.cfg`, `on`) are solved in this item together with the core; those switched off are not part of it (2026-12-23)
- Everything is tested well, the plug-ins included (2026-12-23)

## Log

- 2026-12-11 — created (source measure:464)
- 2026-12-11 — related item polozky-v-kontextove-nabidce-jsou-orezane done in feature 464
- 2026-12-13 — moved to Next
- 2026-12-23 — moved to Next position 3
- 2026-12-23 — maintainer 2026-12-23: moved up, right behind the items of the running batch
- 2026-12-23 — added to Decisions
- 2026-12-23 — the shipped plug-ins belong to this item; maintainer 2026-12-23
- 2026-12-23 — added to Problem
- 2026-12-23 — added to Evidence
- 2026-12-23 — added to Expected
- 2026-12-23 — added to Decisions
- 2026-12-24 — verified at 9c86ff311: window probe of 527 with patched languages at 9c86ff311: LoadStr texts of DB Viewer, Batch Rename, File Comparator and Code Viewer show ? for letters outside the code page
- 2026-12-24 — run started, feature 546
