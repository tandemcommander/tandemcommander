---
title: Under the UTF-8 code page, A window-text reads into small buffers are left unterminated
type: bug
status: in-progress
severity: 7
area: long-paths
source: measure:464
who: agent
created: 2026-12-11
updated: 2026-12-12
verified: 2026-12-12 cedc5217
effort: -
feature: 465
related: []
depends-on: []
reason: -
---

# Under the UTF-8 code page, A window-text reads into small buffers are left unterminated

## Problem

Under the ANSI code page UTF-8 (65001) - the per-process `activeCodePage` manifest or Windows' *Beta: Use Unicode UTF-8 for worldwide language support* - `GetWindowTextA`, `GetDlgItemTextA` and `WM_GETTEXT` (A) read the text of a Unicode window into a buffer sized in characters. When the UTF-8 form is longer than the buffer, Windows fills the buffer to its last byte and writes **no terminating NUL**, and the return value is the byte length of the whole text, larger than the buffer. A caller that then uses `strlen` or the return value reads (or copies) past its buffer. Text with non-ASCII characters needs 2-4 bytes per character in UTF-8, so a field holding as many characters as the buffer has bytes is enough.

## Evidence

Measured in feature 464 (`specs/464-shell-menu-utf8-labels/evidence/api-truth-table.md`, table *W window*): a 20-byte buffer, a 22-byte text - the buffer filled, no NUL, return 22; with an 8-byte buffer and `Otevří` (8 bytes) - no NUL.

Code-page reads into fixed buffers found by the feature's analysis (fix-log *Independent analysis*): core `pwdmngr.cpp` (`GetDlgItemText` into `SAL_AES_MAX_PWD_LENGTH` buffers - master password fields), `filter.cpp`, `common/winlib.cpp`, `dialogs*.cpp`, `edtlbwnd.cpp`, `salamdr6.cpp`, `menu4.cpp`; plug-ins `ftp` (`dialogs1.cpp` ... `dialogs8.cpp`), `zip` (`dialogs3.cpp`, `prevsfx.cpp`, `selfextr/dialog.cpp`), `dbviewer`, `pictview`. Not every site is reachable with text longer than its buffer (an edit control with `EM_LIMITTEXT` in characters still allows more bytes).

## Expected

Under every ANSI code page a window text read into a fixed buffer is either whole and terminated or refused (`DlgItemTextFitsU8`, feature 214/251) - never unterminated. Reads of user text go wide (`GetWindowTextW` + `SalWToU8`) where the text is UTF-8 in the program; a probe with the UTF-8 manifest copy types texts of 2-4-byte characters up to each field's limit.

## Log

- 2026-12-11 — created (source measure:464)
- 2026-12-11 — related item polozky-v-kontextove-nabidce-jsou-orezane done in feature 464
- 2026-12-12 — moved to Next position 1
- 2026-12-12 — verified at cedc5217: reproduced at cedc5217: UTF-8 manifest copy, master password of 100 Czech letters - access violation in CChangeMasterPassword OK; ACP 1250 fine
- 2026-12-12 — run started, feature 465
