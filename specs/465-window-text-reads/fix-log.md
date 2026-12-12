# Fix log - 465-window-text-reads

Backlog item `under-the-utf-8-code-page-a-window-text-reads-into-small`: under the ANSI code page
UTF-8 (65001), `GetWindowTextA` / `GetDlgItemTextA` / `WM_GETTEXT` (A) into a buffer too small for
the UTF-8 form fill the buffer to the last byte with no NUL and return more than the buffer size
(feature 464, `specs/464-shell-menu-utf8-labels/evidence/api-truth-table.md`, table *W window*).
No maintainer decisions on the item.

## Measurements before (cedc5217)

Build: `build.cmd` Debug x64 of cedc5217 (up to date). Probe `probe/wt_probe.ps1` on the hidden
desktop (`tools/run_on_hidden_desktop.ps1`), registry exported / restored / verified identical.
With `-Acp UTF-8` the probe makes `tcwt_UTF8.exe` next to the exe: the same binary with
`<activeCodePage>UTF-8</activeCodePage>` merged into its manifest (mt.exe, as feature 464).

Rows `mp-*`: Configuration (Last Focused Page = 18, Security) > tick "Use Master Password" > the new
password typed twice (wide `WM_SETTEXT`) > OK, questions answered Yes / OK > Configuration OK; then
the box cleared > the same text in the removal dialog > OK.

| Row | Text | ACP 1250 (`result_before_plain.txt`) | UTF-8 copy (`result_before_utf8.txt`) |
|---|---|---|---|
| mp-ascii | `Probe!Pass1234` | set, accepted back | set, accepted back |
| mp-cz60 | 60 x U+0159 (120 B UTF-8) | set, accepted back | set, accepted back |
| mp-cz100 | 100 x U+0159 (200 B) | set, accepted back | **access violation** in `CChangeMasterPassword::DialogProc(WM_COMMAND, IDOK)` - the program closes with a bug report |
| mp-cz128 | 128 x U+0159 (256 B) | set, accepted back (cut to 127 bytes on both sides) | **access violation** (same) |
| mp-cjk50 | 50 CJK (150 B) | - | set, accepted back - but silently cut to 42 letters (126 B) on both sides |

Totals: plain 8 PASS / 0 FAIL; UTF-8 copy 6 PASS / 4 FAIL.

Notes:
- ES_PASSWORD fields answer no `WM_GETTEXT` of another process: the probe sets them without a
  read-back (`-NoCheck`).
- The registry is written at the exit; the probe decides "set" from the "successfully changed" box.
- The user's own configuration holds FTP passwords: `NotifyAboutMasterPasswordChange` showed "Some
  FTP passwords cannot be decrypted" during the rows; the registry restore undid everything.

## Inventory (two read-only agents, 2026-12-12)

Core (`src/*.cpp`, `src/common/winlib.cpp`): 60 code-page reads - 29 user fields that can hold more
bytes than the buffer, 1 to refuse, 17 short program-set labels, 13 already safe. Built plug-ins: 55
(ftp 23, zip 20 incl. `selfextr`, pictview 9, dbviewer 4, sftp 4, shared winliblt 3, regedt 3,
undelete 2, codeview 1, filecomp 1). Plug-ins that are off (noted only, FR-010): unrar 5, automation
2, checkver 2, demoplug 2, mmviewer 1, unole 1. The per-site table is in *Sites* below, filled in as
each site is changed.

## Decisions

(see spec.md *Clarifications*)

## Implementation

1. **Shared rule** `src/common/salwintext.h` (header-only): `SalWToCpBuf`, `SalGetWindowTextCp`,
   `SalGetDlgItemTextCp`, `SalWindowTextFitsCp`, `SalWindowTextCpLen` (contract
   `contracts/window-text-read.md`). saltests `src/saltests/wt465_tests.inc`: code pages 1250 / 932 /
   65001 (exact fit, one byte over, whole-character cut, surrogate pair never split, lone surrogate,
   bufSize 0 / 1), a real hidden EDIT window against `GetWindowTextA` (equal bytes for every text that
   fits), and `CompatA465`: a text over 127 bytes read into 128 gives the same bytes as the former A
   read whenever that read terminated. saltests 657,762 -> 657,799, 0 failed; the UTF-8 manifest copy
   of saltests.exe 657,719 / 0 (fewer checks: conditional ones, as in 464).
2. **Fallbacks without memory** (class F): `SalGetWindowTextU8` returns an empty text; core and
   winliblt `CTransferInfo::EditLine(char*)` refuse the field (empty + `ErrorOn`) instead of a
   code-page read into the caller's buffer.
3. **Number fields** (class N): core `CTransferInfo::EditLine` double / int / __int64 and winliblt
   double / int read whole (`WinLibReadNumberText` / `SalGetWindowTextCp` into 128 / 64 / 96 bytes - the
   whole text of a 30 / 15 / 25-unit field in any code page); not whole = "?" = the usual "invalid
   number". The __int64 form called `CharUpper` on the possibly unterminated buffer.
4. **Master Password** (`pwdmngr.cpp`, 10 reads): `ReadMasterPasswordField` =
   `SalGetDlgItemTextCp(..., SAL_AES_MAX_PWD_LENGTH)` - the code-page bytes, at most 127, a
   whole-character prefix; buffers wiped after use. A new password that is not whole is refused with
   the new `IDS_MASTERPASSWORD_TOOLONG` (13908, free slot of bundle 869); the new / retype fields are
   limited to 127 units (single-byte code pages never reach the refusal by typing); entered passwords
   are used as read (compatibility, saltests `CompatA465`).

## Measurements after

| Row | ACP 1250 (`result_after_plain.txt`) | UTF-8 copy (`result_after_utf8.txt`) |
|---|---|---|
| mp-ascii | set, accepted back | set, accepted back |
| mp-cz60 | set, accepted back | set, accepted back |
| mp-cz100 | set, accepted back | **refused "The Master Password is too long."**, dialog stays, nothing set |
| mp-cz128 | refused (128 units set by WM_SETTEXT, which ignores the 127-unit limit; typing stops at 127) | refused |
| mp-cjk50 | - | refused (was: silently cut to 42 letters) |

Totals: plain 8 / 0, UTF-8 copy 10 / 0 (before: 8 / 0 and 6 / 4 with two crashes).

## Sites

(filled in during implementation)

## Findings fixed on the way

## Translations

## Review
