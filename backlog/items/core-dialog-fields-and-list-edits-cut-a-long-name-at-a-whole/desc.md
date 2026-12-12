---
title: Core dialog fields and list edits cut a long name at a whole letter instead of refusing it
type: bug
status: in-progress
severity: 6
area: long-paths
source: leftover:465
who: agent
created: 2026-12-12
updated: 2026-12-12
verified: 2026-12-12 992298da
effort: M
feature: 468
related: []
depends-on: []
reason: -
---

# Core dialog fields and list edits cut a long name at a whole letter instead of refusing it

## Problem

A name longer than the buffer behind a core dialog field or an in-place list edit is stored shortened, without a message. The edit controls limit the text in UTF-16 units (`MAX_PATH` = 260), but the buffers behind them hold `MAX_PATH` UTF-8 bytes, so a name of letters that take 2-4 bytes fits the field and not the buffer. Since feature 093 (contract D4) such text is cut at a whole letter - never inside a character, but still cut. The standing rule of `CLAUDE.md` is "a path or name is never cut - refuse". Feature 465 made the window-text reads behind these fields whole or refused where the program had a code-page read; these two core readers already read wide and were left as they are.

## Evidence

At b766578b (branch 465-window-text-reads):
- `src/common/winlib.cpp:1084-1096` `CTransferInfo::EditLine(int, char*, int, ...)`: "feature 093 (contract D4): when the ... does not fit" - `SalWToU8Truncate(w, buffer, bufferSizeInChars)`.
- `src/common/winlib.cpp:1198-1200` `SalGetWindowTextU8`: the same cut; used by `src/edtlbwnd.cpp` `CEditListBox::OnSaveEdit` (`SalGetWindowTextU8(EditLine->HWindow, DispInfo.Buffer, MAX_PATH)`), the in-place edit of every edit list box (User Menu, Hot Paths, file masks, ...).
- Probe `specs/465-window-text-reads/probe/wt_probe.ps1 -Only limit`, row `limit-elb-cjk100` (`result_limits_plain.txt`): a User Menu item renamed in place to 100 CJK letters (300 bytes) - stored as the first 86 letters, nothing asked.

## Expected

A text that does not fit the buffer behind a core field is refused with a message (the path message `IDS_TOOLONGPATH` for paths, `IDS_TEXTTOOLONG` for other texts), the dialog or the in-place edit stays open and keeps what was typed; nothing is stored shortened. Where a larger buffer is cheap (a heap copy), the text is kept whole instead.

## Notes

- Feature 251 added `DlgItemTextFitsU8` for dialogs whose fields are measured whole before a fixed buffer reads them; this item is the remaining generic path (every `EditLine(char*)` without such a check, and the edit list boxes).
- The owners of an edit list box get the text through `EDTLBN_GETDISPINFO` with `BufferLen = MAX_PATH - 1`; refusing needs the list box to keep the edit open and show the message.
- Severity 6: names are cut only when longer than about 86 CJK letters or 130 Czech letters; the cut is visible in the list afterwards.

## Log

- 2026-12-12 — created (source leftover:465)
- 2026-12-12 — related item under-the-utf-8-code-page-a-window-text-reads-into-small done in feature 465
- 2026-12-12 — moved to Next position 2
- 2026-12-12 — verified at 992298da: reproduced at 992298da: wt_probe limit-elb-cjk100 - 100 CJK letters in the User Menu in-place edit stored as 86, nothing asked; EditLine(char*) still cuts via SalWToU8Truncate
- 2026-12-12 — run started, feature 468
