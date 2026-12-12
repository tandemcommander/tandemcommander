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

### Configuration fields (rows `info-*`, `arch-*`)

Configuration opened on page 6 (Appearance, info line template, the configuration keeps 199 bytes)
or 27 (External Archivers, item 0 selected; the loader reads `MAX_PATH + 1` bytes), the text typed
whole (wide `WM_SETTEXT`), Configuration OK. Negative control: the HEAD0 exe (cedc5217) built in a
side worktree (`msbuild salamand.vcxproj`, own `OPENSAL_BUILD_DIR`, the runtime files of the current
build copied beside it) - `result_fields_before_*.txt`; after: the rows in `result_after_*.txt`.

| Row | Text | HEAD0, ACP 1250 | HEAD0, UTF-8 copy | after (both) |
|---|---|---|---|---|
| info-ascii | `Probe: $(FileName)` | kept | kept | kept |
| info-cjk60 | 60 CJK (180 B) | kept | kept | kept |
| info-emoji49 | 49 x U+1F600 (196 B) | kept | kept | kept |
| info-emoji50 | 50 x U+1F600 (200 B) | **accepted, cut to 49** | **accepted, cut to 49** | refused "The text is too long", field as typed |
| info-cjk199 | 199 CJK (597 B) | **accepted, cut to 66 letters** | **accepted, cut to 66 letters** | refused, field as typed |
| arch-cjk80 | `C:\` + 80 CJK + `.exe` (247 B) | **stored as `C:\????...????.exe`** (code-page read of a UTF-8 setting) | kept | kept |
| arch-cjk90 | `C:\` + 90 CJK + `.exe` (277 B) | **stored as `?`s** | **accepted, cut to 261 bytes - `.exe` lost** | refused "The path specified is too long.", field as typed |

Totals of the whole probe after (with the rows `elb-*`, `info-sel` of review 1 and `mp-case` of review 2): plain 34 PASS /
0 FAIL, UTF-8 copy 36 / 0 (registry restored and identical each time). HEAD0 field rows: plain 10 /
4, UTF-8 copy 11 / 3.

Known limits, measured for Inbox items (`-Only limit`, INFO rows, `result_limits_plain.txt`, ACP
1250): `limit-elb-cjk100` - a User Menu item renamed in place to 100 CJK letters is stored as 86
(the 093 D4 whole-letter cut; Inbox `core-dialog-fields-and-list-edits-cut-a-long-name-at-a-whole`);
`limit-mp-cyr` - a Master Password `Пароль1` is removed by typing `??????1` (code-page bytes since
Open Salamander, kept for compatibility; Inbox
`a-master-password-with-letters-outside-the-system-code-page`).

Not driven by the probe (T016) - FR-009 / *Expected* "a probe types up to each field's limit" is met
only in part: the numeric fields and the FTP / ZIP / DBViewer fields are not typed by the probe. They go
through the same readers, whose saltests checks use a real EDIT window (`wt465_tests.inc`); typing
into them under the system-wide UTF-8 setting is a line of the release checklist (person check).

Other checks after the review fixes: saltests 657,808 checks, 0 failed; the UTF-8 manifest copy
of saltests.exe 657,731 / 0; `python tools/check_encoding.py --strict` TOTAL 0; `build.cmd full`
BUILD SUCCEEDED.

## Sites

Classes (spec FR-002..FR-006): **U** UTF-8 user text - wide read, whole or refused; **C** code-page
user text - `SalGetWindowTextCp` / `SalGetWindowTextCpAlloc`, whole or refused; **N** number - read
whole, not whole = invalid; **L** label / program text - terminated at a whole character; **F**
fallback without memory - no A read; **S** safe as it was (W read, buffer as large as the control's
limit in bytes, or dead code).

| Where | Sites | Class | Now |
|---|---|---|---|
| `src/common/winlib.cpp` `CTransferInfo::EditLine` char* / double / int / __int64, `SalGetWindowTextU8` | 5 | F, N | refuse without memory; numbers read whole (item 3) |
| `src/plugins/shared/winliblt.cpp` EditLine char* / double / int | 3 | F, N | the same |
| `src/pwdmngr.cpp` | 10 | C | 127 code-page bytes, a longer new password refused (item 4) |
| `src/cfgimpdlg.cpp` GetPassword | 1 | C | the same reader as pwdmngr (was a mid-character cut) |
| `src/dialogsp.cpp` packers, unpackers, external archivers (StoreControls, EN_CHANGE copy) | 10 | U | heap UTF-8; a value longer than the loader's `MAX_PATH + 1` refused in Validate (`IDS_TOOLONGPATH`); sets with `SalSetDlgItemTextU8` |
| `src/dialogs5.cpp` info line template | 1 | U | heap UTF-8, refused at >= 200 bytes (`IDS_TEXTTOOLONG`, new) |
| `src/dialogs5.cpp` installed plug-ins text, task list PID | 2 | L, N | `SalGetDlgItemTextU8`; `LB_GETTEXTLEN` + W read |
| `src/dialogs2.cpp` cluster size combo | 1 | N | whole or 0 |
| `src/dialogs2.cpp` labels (unknown text, welcome caption, plug-in language title, SLG headers) | 5 | L | `SalGetDlgItemTextCp` / `SalGetWindowTextCp` |
| `src/dialogs.cpp` speed limit / ignore-menu text / beta date format / OldOK | 4 | N, L | whole or invalid; U8 reads; OldOK read with `_countof` (was 100 into 30 bytes) |
| `src/dialogs3.cpp` speed limits x2, drive-info title, pack dialog extension swap | 4 | N, L, U | whole or invalid; `SalWToU8Truncate`; the typed name kept as wide text and set back unless it fits and the extension changes |
| `src/fileswn5.cpp` quick rename sizing | 1 | L | `SalWToU8Truncate` |
| `src/filter.cpp` quad-word edit, edit text | 2 | N | `SalGetWindowTextCp` into the full-size buffer |
| `src/finddlg1.cpp`, `src/finddlg2.cpp` button / status text | 2 | L | `SalGetDlgItemTextCp`, `_snprintf_s(_TRUNCATE)` |
| `src/menu4.cpp` button text | 1 | L | `SalGetWindowTextU8` |
| `src/salamdr6.cpp` window text dump (`EnumChildProc`) | 2 | L | `SalGetWindowTextCp(..., Remains)` (the iterator ran past the buffer) |
| ftp `dialogs1` checkbox edit line | 1 | C | whole or empty |
| ftp `dialogs3` caret helper, parser test rules | 2 | L, U | Cp; heap `SplGetWindowTextU8Alloc` |
| ftp `dialogs4` column name / description, raw listing x2, target path | 5 | C, U | whole or refused (`IDS_TEXTTOOLONG` 10044, new); raw listing heap Cp; path `SplGetWindowTextU8` + `SplShowNameTooLong` |
| ftp `dialogs4`, `dialogs7` attribute numbers (`FTPGetNumAttrText`) | 4 | N | whole and 3 bytes, else invalid |
| ftp `dialogs5`, `dialogs6` labels | 4 | L | Cp |
| ftp `dialogs8` history combo, LIST command, browse dir, caption, proxy script caret | 6 | U, C, L | whole or refused; LIST limit `FTPCOMMAND_MAX_SIZE - 1`; initial dir "" when not whole |
| zip `dialogs` volume size | 1 | N | not whole = "" (invalid) |
| zip `dialogs2` target dir, command, SFX texts (message, title, text, button, vendor, WWW) | 9 | C | `ZipGetDlgFieldCp` - refused with `IDS_TEXTTOOLONG` (1203, new); message text heap Cp |
| zip `dialogs2` OnTargetDir, `dialogs3` comment / wait-for | 3 | C, L | Cp; comment and wait-for refused when too long |
| zip `prevsfx` preview link | 2 | L | length from the Cp reader; the link opened only when whole |
| pictview about labels, zoom, numeric filter, page, menu button, print number / scale, status bar | 9 | L, N | Cp / whole or ignored / heap / U8 / `SB_GETTEXTW` + `SalWToCpBuf` |
| dbviewer history combo, record number, CSV separator, clear history | 4 | C, N | whole or refused (`IDS_TEXTTOOLONG` 11524, new) / invalid / wide text kept |
| sftp `GetDlgItemTextU8` fallback, octal mode, mtime | 4 | F, N | -1 without memory; octal: Cp, whole required at OK; mtime: Cp, terminated (`_atoi64` stops at the first non-digit, so a cut text cannot change the number) |
| regedt number fields (`RegEdtReadNumberText`) | 3 | N | "" when not whole (rejected by the parsers) |
| undelete label, title | 2 | L | `SplGetWindowTextU8` |
| codeview `GetDlgInt` | 1 | N | whole, else the default |
| filecomp tooltip | 1 | L | `SalGetWindowTextCp(_countof)` |

| `src/edtlbwnd.cpp` `CEditListBox::OnSaveEdit` "is the in-place edit empty?" (review 1, M1) | 1 | L | `GetWindowTextLengthW > 0` (an A read into 2 bytes read a name starting with a CJK letter or an emoji as empty under UTF-8 and dropped the edit) |

Left as they are (class S, checked): core `dialogs3.cpp` 2 sites, `dialogs6.cpp`, `editwnd.cpp`,
`filter.cpp` `CB_GETLBTEXT`, `gui.cpp` 2 sites, `winlib.cpp` outside
`INSIDE_SALAMANDER`; regedt `finddlg2.cpp` (commented out); 7za `Window.h` (not compiled into the
plug-in); portables WTL headers (unused). Plug-ins that are off (FR-010, noted only): unrar 5,
automation 2, checkver 2, demoplug 2, mmviewer 1, unole 1. `selfextr` out of scope (spec
*Clarifications*; not built here, no `.sfx` ships - feature 379): `selfextr/dialog.cpp` 480 and 497
(the link text, `GetWindowText` into `MAX_PATH`), 595 and 751 (the target path, `WM_GETTEXT` into
`MAX_PATH`), `selfextr/extended.cpp` 430 (the password into `MAX_PASSWORD - 1`).

## Findings fixed on the way

All severity 5 or less (stop-rules rule 11), fixed with the feature:

1. **Packer pages read a UTF-8 setting as code page** (`dialogsp.cpp`): the packers, unpackers and
   external archivers configuration is UTF-8 (registry `SalRegQueryValueExW8`, run through
   `SalCreateProcess` UTF-8), but the pages set and read the fields with A calls - a program path with
   a letter outside the code page was stored as `?` (row `arch-cjk80`, HEAD0 plain). Now UTF-8 both
   ways. Probe rows `arch-*`.
2. **Unpacker masks buffer** (`dialogsp.cpp`): `masksStr` was smaller than the read into it; now
   `MAX_PATH + 2`.
3. **OldOK** (`dialogs.cpp`): a read of 100 bytes into a 30-byte buffer.
4. **Window text dump** (`salamdr6.cpp` `EnumChildProc`): `GetWindowTextA` returned more than
   `Remains` under UTF-8, so the iterator ran past the buffer.
5. **PictView `CleanNonNumericChars`**: worked on a possibly unterminated fixed buffer; now heap.
6. **FTP `CheckboxEditLine`**: `strcpy` of a possibly unterminated read into the field.
7. **Configuration import password** (`cfgimpdlg.cpp`): cut in the middle of a character; now the
   Master Password reader (the same bytes the Master Password dialog stores).
8. **Silent cut of long templates and paths** (info line, archiver program): accepted and cut on
   every code page (rows `info-emoji50`, `info-cjk199`, `arch-cjk90`); now refused.

9. **Info line error selection** (review 1, N2): once the template was read as UTF-8, the byte
   positions of `ValidateInfoLineItems` went to `EM_SETSEL` unconverted - with Czech letters before an
   unknown variable the selection was shifted (row `info-sel`: 7..24 `oSuchVariable465)`,
   `result_sel_before_plain.txt`). Now converted to UTF-16 units (-1 kept): 4..24
   `$(NoSuchVariable465)`, as HEAD0 under ACP 1250.
10. **ZIP comment after a refusal** (review 1, N3): the refused comment's cut prefix was left in the
    archive object's buffer; now read into a copy and copied only when whole.
11. **Master Password confirmation compared without case** (review 2, older code, severity 4):
    `CChangeMasterPassword::EnableControls` used `stricmp`, so `Secret` / `secret` enabled OK and the
    first was stored. Now `strcmp`; row `mp-case`: before OK enabled (`result_case_before_plain.txt`),
    after disabled.
12. **FTP refusals moved to `Validate`** (review 2): the too-long LIST command (Connect > Advanced)
    was refused in `Transfer`, after the proxy list, target path, server type and transfer mode had
    already been written back to the bookmark; the custom column name / description likewise (nothing
    stored before it there). Both are now refused in `Validate` (`SalWindowTextFitsCp`); the
    `Transfer` checks stay as guards.

## Translations

Stop-rules §2.13, modules salamand, ftp, zip, dbviewer. Entries: salamand `IDS_TEXTTOOLONG`,
`IDS_MASTERPASSWORD_TOOLONG`; ftp, zip, dbviewer `IDS_TEXTTOOLONG`. Dry run: gaps salamand 2 per
language (~250 characters), ftp / zip / dbviewer 1 per language (~40). Merge with DeepL
(`--formality prefer_more --budget`): 2,112 + 3 x 320 characters, 0 validation failures (the
duplicate-accelerator counts 148 / 33 / 17 / 17 are older). Read back; pins in
`translations/ui-overrides.json`: salamand hu / ro `IDS_MASTERPASSWORD_TOOLONG` (the established
term), nl `IDS_TEXTTOOLONG` (formal register); zip cs, ro `IDS_TEXTTOOLONG`. Merged again with the
pins; `slt --verify` round trip byte-exact (306 files); `build.cmd full` BUILD SUCCEEDED. Layout
drift rows (older, not from these strings): cs 30, de 35, fr 42, nl 39, hu 34, ro 37, sk 31, es 39.

## Review

### Review 1 (independent agent, refute-first, 2026-12-12)

Re-ran the probe on the UTF-8 copy (24 / 0, registry identical), saltests (657,808 / 0), the
encoding guard (0), and a mutation test of `wt465_tests.inc` in a scratch program: a surrogate pair
counted as two letters (2 checks fail), no terminator on a cut (10-12 fail), the whole-check off by
one (6 fail); the correct header 46 / 0. Checked: the packer settings really are UTF-8 (and an old
code-page value still shows through `SalSetWindowTextU8`'s fallback), `Validate` runs before every
fixed buffer, the SFX settings deep copies, regedt's -1, the UTF-8 sinks of the labels switched to
U8, no other A read in built code.

| Finding | Severity | Done |
|---|---|---|
| **M1** `edtlbwnd.cpp` `OnSaveEdit`: A read into 2 bytes, recorded as safe - under UTF-8 a name starting with a CJK letter or an emoji read as empty and the rename dropped silently (`ř` left the buffer unterminated) | MUST | fixed (`GetWindowTextLengthW`); probe rows `elb-*` (User Menu item renamed in place, the registry read after the exit): unfixed build UTF-8 6 / 2 (`elb-cjk`, `elb-emoji` lost - `result_elb_before_utf8.txt`), plain 8 / 0; fixed: all PASS |
| N1 an old master password over 127 bytes under a DBCS code page (932) is not covered by `CompatA465` (the manifest cannot switch to 932 here) | note | a line of the release checklist (person check on a Japanese system) |
| N2 info line error selection shifted for Czech letters | note (severity 3) | fixed, finding 9, row `info-sel` |
| N3 ZIP comment keeps a cut copy after a refusal | note (severity 2) | fixed, finding 10 |
| N4 `selfextr` sites not listed one by one | note | listed in *Sites* |
| N5 closing steps open | note | step 8 of the run |
| N6 `SalWindowTextWAlloc465` / `SalWindowTextWFree465`: the feature number in a shared API name | note | renamed `SalWindowTextWAlloc` / `SalWindowTextWFree` |

### Review 2 (independent agent, refute-first, 2026-12-12)

No MUST. Re-ran saltests (657,808 / 0), the encoding guard (0) and the probe on the UTF-8 copy (34 /
0, registry identical); grepped every remaining A read in built code (all as *Sites* says); checked
the callers of the ZIP `GetSettings`, `CCommentDialog::Save`, the packers' `SetPacker` heap copies,
the info line's 200 bytes, the `CSfxSettings` copies. A test with `activeCodePage` `ja-JP` changes
`GetACP()` to 932 but window-text A reads still convert with the system code page 1250 - the
manifest cannot imitate a 932 system (review 1's N1 stays a person check).

| Finding | Severity | Done |
|---|---|---|
| S1 FTP LIST command refused in `Transfer` after other fields were written back to the bookmark (`dialogs8.cpp`); the column name / description the same way (`dialogs4.cpp`, cosmetic) | 2-3 | fixed, finding 12 |
| S2 *Expected* / FR-009: the probe does not drive the plug-in fields (FTP, ZIP, DBViewer) or the number fields | - | stated as partial: those fields go through the readers the saltests check with a real EDIT window; typing into them is a line of the release checklist |
| N `pwdmngr.cpp` the new / retyped Master Password compared with `stricmp` (older code) | 4 | fixed, finding 11, row `mp-case` |
| N `ftputils.h`: `FTPGetNumAttrText` placed between `FTPTextToU8`'s comment and its definition | 0 | moved below it |
| N sftp mtime read without the whole check while *Sites* said "whole required" | 0 | *Sites* corrected (harmless: `_atoi64`) |
| N winliblt `EditLine(char*)` with `bufferSize == 0` now marks the field an error | 0 | no caller passes 0 (grep of the tree) |
| N pack dialog: a typed path is put back when the extension cannot be changed | - | intended (*Sites*) |

### Review 3 (independent agent, refute-first, 2026-12-12)

No MUST. Re-ran the probe on the UTF-8 copy (36 / 0, registry identical) and saltests (657,808 /
0); grepped every A window-text read left in built code (four, each safe: `dialogs3.cpp:2490` behind
`DlgItemTextFitsU8`, `dialogs6.cpp:1960` terminated, `gui.cpp:1941` tests only `buff[0]`, 7za
`Window.h` not compiled); checked the Master Password bytes, `cfgimpdlg`, the packer heap copies, the
ZIP settings and comment, regedt, the FTP history combo and the last commit's `Validate` additions.

Only severity 1-3 findings, so the run stops fixing and records them (the maintainer's rule):

| Finding | Severity | Done |
|---|---|---|
| S1 DBViewer CSV *Other* separator refused in `MyTransfer` after `ValueSeparator` / `TextQualifier` were written to the live configuration | 3 | Inbox `dbviewer-csv-options-an-other-separator-refused-after-part` |
| S2 FTP parsing rules: the *Test* error selection is a UTF-8 byte offset given to `EM_SETSEL` (the `Validate` site had it before) | 2 | Inbox `ftp-parsing-rules-the-error-is-selected-at-a-byte-position` |
| N1 the `mp-*` rows pass a refusal whatever the length, so a wrongly refused short password would not fail them | 1 | accepted: the recorded results show `mp-ascii` / `mp-cz60` set and accepted back, which is what the fix-log claims |
