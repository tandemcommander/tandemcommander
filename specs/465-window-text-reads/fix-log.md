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

## Sites

(filled in during implementation)

## Findings fixed on the way

## Translations

## Review
