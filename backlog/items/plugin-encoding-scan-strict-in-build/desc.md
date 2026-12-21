---
title: Plug-in encoding defects fixed and the strict plug-in scan in the build
type: tech-debt
status: in-progress
severity: 3
area: tooling
source: leftover:255
who: agent
created: 2026-10-20
updated: 2026-12-21
verified: 2026-12-21 c8d37d8f4
effort: M
feature: 522
related: [check-encoding-skips-header-files, dbviewer-field-length-separator, renamer-wtf8-names-shown-as-mojibake, uniso-hfs-names-lossy-surrogates, uniso-joliet-file-names-wtf8-garbled]
depends-on: []
reason: -
---

# Plug-in encoding defects fixed and the strict plug-in scan in the build

## Problem

`tools/check_encoding.py --plugins` is a report only (feature 239): it never fails and the build
does not run it, so a new encoding defect in a plug-in passes unnoticed. Feature 255 (stopped
after its second review; the work is on branch `255-plugin-encoding-findings`, not on `main`) gave
the 78 findings verdicts: 68 annotated as harmless on the branch, 10 real defects with their own
items - and review 2 showed one more annotated site is real (FTP,
`ftp-wtf8-name-listing-round-trip`). Once the branch is finished and the items of the **shipped**
plug-ins are closed, the scan of the shipped plug-ins reports 0 and can guard the build like the
core's scan does.

Merged from `dbviewer-field-length-separator` (DB Viewer: a field length of 1000 or more shows a broken thousands separator):

DB Viewer's *Columns* dialog shows each column's length with `PrintDiskSize(..., 2)` ("1 024
bytes"). The number carries the locale's thousands separator as UTF-8 (feature 041), the word
"bytes" is code-page text, and the result is put into the list with `ListView_SetItemText` (the A
message, code page). With a separator outside ASCII - the no-break space of Czech, French,
Russian and other locales - a length of 1000 or more reads "1Â 024 bytes". Shorter lengths, and
locales with ',' or '.', are not affected.

Merged from `renamer-wtf8-names-shown-as-mojibake` (Renamer: the preview shows a name with an unpaired surrogate as mojibake):

The Batch Renamer's (Ctrl+Shift+R) preview list decides "UTF-8 or code page" for each text with a
raw strict `MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, ...)`. A name with an unpaired
UTF-16 surrogate (legal on NTFS) is WTF-8 in the program since feature 066, which that call
rejects, so the text takes the code-page branch: the preview shows such a file's old and new name
as mojibake - the whole name, not only the surrogate. Only names holding an unpaired surrogate are
affected; everything else is valid UTF-8 and takes the wide path. Display only - the rename
itself uses the names, not the preview text.

Merged from `uniso-hfs-names-lossy-surrogates` (ISO plug-in: HFS+ names with an unpaired surrogate are changed to U+FFFD):

The ISO plug-in (UnISO) converts HFS+ names (UTF-16) to UTF-8 with a lenient
`WideCharToMultiByte(CP_UTF8, 0, ...)`, so an unpaired surrogate in a name becomes U+FFFD. The
listing shows a different name than the image holds, the file is extracted under that name, and
two names that differ only in their unpaired surrogates become one name (the second extraction
asks to overwrite the first). The Joliet and UDF readers of the same plug-in convert with the
WTF-8 `SplWToU8` first (feature 089); HFS+ was left out. (Joliet *file* names are then damaged by
`EnsureU8Name` - item `uniso-joliet-file-names-wtf8-garbled`; HFS+ does not call it.) The root
folder name (`GetRootName`) has the same conversion.

Merged from `uniso-joliet-file-names-wtf8-garbled` (ISO plug-in: a Joliet file name with an unpaired surrogate is garbled, other letters too):

The ISO plug-in (UnISO) converts a Joliet name (UCS-2) to UTF-8 with the WTF-8 `SplWToU8`
(`ConvJolietName`), so an unpaired surrogate is kept as its 3-byte form. For **files** (not
folders) the listing then also calls `EnsureU8Name`, whose raw strict UTF-8 probe rejects that
form and re-reads the whole name in the system code page. The name in the listing - and the
extracted file - is garbled, and so is every other non-ASCII letter of it: `a<U+D800>č.txt`
becomes `aí €ÄŤ.txt` with cp1250. Folders skip `EnsureU8Name` and keep their name.

## Evidence

`specs/255-plugin-encoding-findings/verdicts.md` (branch `255-plugin-encoding-findings`) (the 78 rows) and `fix-log.md`; at the end of
feature 255 the scan reports 10 findings: 5 in shipped plug-ins (DB Viewer 1, Renamer 1, UnISO 3 -
the items this one depends on) and 5 in plug-ins that are off (Automation 1, CheckVer 1,
Multimedia Viewer 1, UnMIME 2). `build.cmd` runs only `check_encoding.py --strict` (the core).
The scan reads `*.cpp` only - headers are item `check-encoding-skips-header-files`.

Merged from `dbviewer-field-length-separator` (DB Viewer: a field length of 1000 or more shows a broken thousands separator):

By reading, at e849e68c: `src/plugins/dbviewer/dialogs.cpp` `CColumnsDialog::SetLVTexts` (the
"len" column). `PrintDiskSize` encoding: `src/plugins/shared/spl_gen.h` (feature 067 note).
Reported by `python tools/check_encoding.py --plugins` (`utf8-to-legacy-sink`); verdict in
`specs/255-plugin-encoding-findings/verdicts.md` (branch `255-plugin-encoding-findings`).

Merged from `renamer-wtf8-names-shown-as-mojibake` (Renamer: the preview shows a name with an unpaired surrogate as mojibake):

By reading, at e849e68c: `src/plugins/renamer/preview.cpp` (the `LVN_GETDISPINFOW` text branch:
strict probe, then `CP_ACP`). Reported by `python tools/check_encoding.py --plugins`
(`strict-probe-rejects-wtf8`); verdict in `specs/255-plugin-encoding-findings/verdicts.md` (branch `255-plugin-encoding-findings`). The
rule's definition: `tools/check_encoding.py` (feature 066 invariant).

Merged from `uniso-hfs-names-lossy-surrogates` (ISO plug-in: HFS+ names with an unpaired surrogate are changed to U+FFFD):

By reading, at e849e68c: `src/plugins/uniso/hfs.cpp` `CHFS::GetRootName` and the directory
listing loop below it (both `WideCharToMultiByte(CP_UTF8, 0, fileNameW, nameLen + 1, ...)`); for
comparison `iso9660.cpp` `ConvJolietName` and `udf.cpp` `DecodeOSTACompressed`. Reported by
`python tools/check_encoding.py --plugins` (`lossy-lenient-at-intake`, 2 lines); verdicts in
`specs/255-plugin-encoding-findings/verdicts.md` (branch `255-plugin-encoding-findings`).

Merged from `uniso-joliet-file-names-wtf8-garbled` (ISO plug-in: a Joliet file name with an unpaired surrogate is garbled, other letters too):

Found by the review of feature 255 (`specs/255-plugin-encoding-findings/fix-log.md`, *Review*, branch `255-plugin-encoding-findings`),
by reading and a Python emulation of the same conversions, at e849e68c:
`src/plugins/uniso/iso9660.cpp` (the file branch of the directory listing: `ConvJolietName`, then
`EnsureU8Name` with the comment "A no-op for Joliet"), `src/plugins/uniso/uniso.cpp`
`EnsureU8Name` (`MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, ...)`). Reported by
`python tools/check_encoding.py --plugins` (`strict-probe-rejects-wtf8`, `uniso.cpp`); verdict
in `specs/255-plugin-encoding-findings/verdicts.md` (branch `255-plugin-encoding-findings`).

## Expected

`build.cmd` fails when a shipped plug-in (`plugins.cfg` on) has an unannotated finding, and passes
at the tree's state; plug-ins that are off are still reported, not failed.

Merged from `dbviewer-field-length-separator` (DB Viewer: a field length of 1000 or more shows a broken thousands separator):

With a Czech locale, a column of length 1024 reads "1 024 bytes" (a real no-break space) in the
*Columns* dialog; `check_encoding.py --plugins` no longer reports `dialogs.cpp`.

Merged from `renamer-wtf8-names-shown-as-mojibake` (Renamer: the preview shows a name with an unpaired surrogate as mojibake):

A file named `Lone<U+D800>.txt` shows in the preview as the core shows it in the panel;
`check_encoding.py --plugins` no longer reports `preview.cpp`.

Merged from `uniso-hfs-names-lossy-surrogates` (ISO plug-in: HFS+ names with an unpaired surrogate are changed to U+FFFD):

An HFS+ image holding `Lone<U+D800>.txt` lists and extracts that name unchanged (WTF-8 in the
program, the lone surrogate on NTFS); `check_encoding.py --plugins` no longer reports `hfs.cpp`.

Merged from `uniso-joliet-file-names-wtf8-garbled` (ISO plug-in: a Joliet file name with an unpaired surrogate is garbled, other letters too):

A Joliet image holding the file `a<U+D800>č.txt` lists and extracts it under that name (WTF-8 in
the program, the lone surrogate on NTFS); `check_encoding.py --plugins` no longer reports
`uniso.cpp`.

The four defects merged into this item are fixed first, each with a test that fails before the fix; then the strict scan is switched on.

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Approach

An option such as `--plugins --strict` that fails only on files of plug-ins that are on in
`plugins.cfg`, run by `build.cmd` next to the core's scan. A file under `shared/` counts only when
a shipped plug-in's project builds it (`shared/lukas/utildlg.cpp`, for one, is built by none).
Measure with a negative control (one added sink line fails the build).

Merged from `dbviewer-field-length-separator` (DB Viewer: a field length of 1000 or more shows a broken thousands separator):

Compose the text as UTF-8 (number + `LoadStrU8` word, or ask for an ASCII number) and hand it to
the list as UTF-16 (`ListView_SetItemTextW` + `SplU8ToWAlloc`), as the same function already does
for Unicode column names.

Merged from `renamer-wtf8-names-shown-as-mojibake` (Renamer: the preview shows a name with an unpaired surrogate as mojibake):

Decode with the WTF-8 helper `SplU8ToW` (`splunicode.h`, feature 089), keep the code-page fallback
for what it still rejects (resource strings). Probe on the hidden desktop with a lone-surrogate
fixture as feature 066/089 did.

Merged from `uniso-hfs-names-lossy-surrogates` (ISO plug-in: HFS+ names with an unpaired surrogate are changed to U+FFFD):

`SplWToU8` (`splunicode.h`) as in `iso9660.cpp`. The listing buffer holds 3 bytes per unit; the
root name buffer does not (`udfiso.cpp`, `char rootName[128]` for up to 255 units - a long
non-ASCII HFS+ volume name is refused and no label shown; review 2 of 255) - refuse or use a heap
buffer, never cut.
A fixture image needs a tool that writes HFS+ with an ill-formed name (or a patched image).

Merged from `uniso-joliet-file-names-wtf8-garbled` (ISO plug-in: a Joliet file name with an unpaired surrogate is garbled, other letters too):

Probe with `SplU8ToW` (WTF-8, `splunicode.h`) in `EnsureU8Name`, or skip `EnsureU8Name` for Joliet
names as the folder branch does. A fixture image can be made with `oscdimg`/IMAPI from an NTFS
folder holding such a file.

## Notes

Changes feature 239's "report only" requirement and the build gate - triage is the maintainer's.
Items for the plug-ins that are off (`automation-script-folder-list-code-page`,
`checkver-log-script-path-garbled`, `mmviewer-open-error-name-mojibake`,
`unmime-progress-title-name-mojibake`) do not block it.

2026-12-20: `forbid-code-page-windows-file-calls-in-plug-ins` lets the compiler refuse code-page file calls. This item keeps what the compiler cannot see: lossy conversions and texts shown in the wrong encoding.

Merged from `dbviewer-field-length-separator` (DB Viewer: a field length of 1000 or more shows a broken thousands separator):

Field lengths of 1000 or more are rare in DBF files; more common in CSV columns.

Merged from `renamer-wtf8-names-shown-as-mojibake` (Renamer: the preview shows a name with an unpaired surrogate as mojibake):

The history combo boxes are not affected: the Renamer links its own `HistoryComboBox`
(`renamer/dialogs.cpp`, `SplU8ToWAlloc`); the same-named function in
`shared/lukas/utildlg.cpp` is built by no project (review of feature 255).

Merged from `uniso-hfs-names-lossy-surrogates` (ISO plug-in: HFS+ names with an unpaired surrogate are changed to U+FFFD):

macOS writes HFS+ names from valid Unicode, so such names come only from other tools or damaged
images; severity is low for that.

Merged from `uniso-joliet-file-names-wtf8-garbled` (ISO plug-in: a Joliet file name with an unpaired surrogate is garbled, other letters too):

Only names with an unpaired surrogate are affected (narrow); the same function serves plain ISO
9660, UDF 8-bit and XDVDFS names, where the bytes are not WTF-8.

## Log

- 2026-10-20 — created (source leftover:255)
- 2026-10-20 — set depends-on=dbviewer-field-length-separator,renamer-wtf8-names-shown-as-mojibake,uniso-hfs-names-lossy-surrogates,uniso-joliet-file-names-wtf8-garbled
- 2026-10-20 — set related=check-encoding-skips-header-files
- 2026-10-20 — set depends-on=dbviewer-field-length-separator,renamer-wtf8-names-shown-as-mojibake,uniso-hfs-names-lossy-surrogates,uniso-joliet-file-names-wtf8-garbled,ftp-wtf8-name-listing-round-trip
- 2026-10-20 — moved to Inbox
- 2026-10-20 — moved to Next position 77
- 2026-10-20 — dependency ftp-wtf8-name-listing-round-trip done in feature 269
- 2026-11-01 — feature 379: two more real defects in shipped plug-ins block a strict scan - tar-wtf8-names-read-in-code-page, uncab-wtf8-flagged-name-refused (adding them to depends-on is the maintainer's step)
- 2026-11-01 — feature 379 review 1: rows 32-34 (automation/strconv.cpp) are a real defect too - automation-ole2t-captions-and-value-names (plug-in off)
- 2026-12-20 — extended after the check of the fork comparison, 2026-12-20
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-21 — Problem of dbviewer-field-length-separator merged in
- 2026-12-21 — Evidence of dbviewer-field-length-separator merged in
- 2026-12-21 — Expected of dbviewer-field-length-separator merged in
- 2026-12-21 — Approach of dbviewer-field-length-separator merged in
- 2026-12-21 — Notes of dbviewer-field-length-separator merged in
- 2026-12-21 — Problem of renamer-wtf8-names-shown-as-mojibake merged in
- 2026-12-21 — Evidence of renamer-wtf8-names-shown-as-mojibake merged in
- 2026-12-21 — Expected of renamer-wtf8-names-shown-as-mojibake merged in
- 2026-12-21 — Approach of renamer-wtf8-names-shown-as-mojibake merged in
- 2026-12-21 — Notes of renamer-wtf8-names-shown-as-mojibake merged in
- 2026-12-21 — Problem of uniso-hfs-names-lossy-surrogates merged in
- 2026-12-21 — Evidence of uniso-hfs-names-lossy-surrogates merged in
- 2026-12-21 — Expected of uniso-hfs-names-lossy-surrogates merged in
- 2026-12-21 — Approach of uniso-hfs-names-lossy-surrogates merged in
- 2026-12-21 — Notes of uniso-hfs-names-lossy-surrogates merged in
- 2026-12-21 — Problem of uniso-joliet-file-names-wtf8-garbled merged in
- 2026-12-21 — Evidence of uniso-joliet-file-names-wtf8-garbled merged in
- 2026-12-21 — Expected of uniso-joliet-file-names-wtf8-garbled merged in
- 2026-12-21 — Approach of uniso-joliet-file-names-wtf8-garbled merged in
- 2026-12-21 — Notes of uniso-joliet-file-names-wtf8-garbled merged in
- 2026-12-21 — order of the work
- 2026-12-21 — merged with the four items it waited for (maintainer 2026-12-20)
- 2026-12-21 — verified at c8d37d8f4: still present at c8d37d8f: --plugins scan never fails and build.cmd does not run it; 18 findings, 8 in shipped plug-ins (dbviewer, renamer, tar, uniso x3, gitclient askpass x2); the four merged sites unchanged
- 2026-12-21 — run started, feature 522
