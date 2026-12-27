---
title: Unpacking to a network server that stops answering hangs the main window
type: bug
status: rejected
severity: 6
area: archives
source: review:555
who: agent
created: 2026-12-26
updated: 2026-12-27
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: merged into unpack-repeated-after-cancel-leaves-or-deletes-an-empty, which holds its whole text; maintainer 2026-12-27
---

# Unpacking to a network server that stops answering hangs the main window

## Problem

When the target of an unpack by an external program is on a server that accepts the connection but no longer answers, the main window stops answering until the server is back or Windows gives up, which can take minutes. Nothing is shown and nothing can be cancelled.

## Evidence

Measured in the independent verification of features 554 + 555 with a loopback SMB folder behind a proxy that stops passing data: at fa9434590 and at 731b3b2a9 alike the window did not answer for the whole 100 s of the freeze, with and without a mark, also after *Cancel* of the unpacker, and went on when the server answered again. So the hang is older than 554. In a stand-alone run one `CreateFileW` on that folder returned only after 535 to 566 s (not measured in the program).

A folder that is gone (a deleted share, a removed `subst` drive) does not hang: the unpacker reports its error.

Which calls of the main thread wait here is not known yet; candidates by reading are the temporary list file and folder in the target (`src/pack1.cpp`), the clean-up after the unpacker, and the refresh of the panel.

## Expected

- First the stacks of the main thread during the freeze are measured, for a custom command with and without `$(TargetPath)` and a predefined unpacker.
- While the server does not answer, the window of the program answers, says what it waits for, and the user can give up; the program can be closed. Giving up leaves no half-finished state that the next operation trips over, and no unpacked or existing file is lost.
- When the server answers again in time, the unpack ends as without the freeze.
- Slow but working servers behave as before.
- If the same wait in other operations (panel refresh, copy) has the same single cause, it is repaired there too; otherwise it is recorded with what was measured.

## Decisions

- Everything has to be repaired and working (the maintainer's words: "vsechno musi byt opravene a funkci") (2026-12-26)
- It does not matter when the work ends; everything has to be repaired, stability and security come first (the maintainer's words: "neni dulezite kdy skoncime, je dulezite aby vse bylo opraveno, stabilita a bezpecnost je na prvnim miste") (2026-12-26)

## Log

- 2026-12-26 — created (source review:555)
- 2026-12-26 — added to Decisions
- 2026-12-26 — moved to Next position 3
- 2026-12-27 — Decisions corrected: the words 'a documented limitation is not a repair' were the recording session's, not the maintainer's
- 2026-12-27 — related item window-freezes-while-unpacked-files-get-the-mark done in feature 557
- 2026-12-27 — moved to Rejected: merged into unpack-repeated-after-cancel-leaves-or-deletes-an-empty, which holds its whole text; maintainer 2026-12-27
