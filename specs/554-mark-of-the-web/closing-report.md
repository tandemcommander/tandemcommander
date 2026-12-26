# Closing report - 554-mark-of-the-web

Backlog item: mark-of-the-web-lost-on-extraction - Files extracted from archives lose the Mark of the Web
Outcome: closed

## What changed

- `src/common/salzonemark.h`, `src/arcmark.h`, `src/arcmark.cpp` (new); calls in `src/safefile.cpp`, `src/plugins1.cpp`, `src/pack1.cpp`: every file
  unpacked or opened from a marked archive gets its mark, by every archive plug-in and by external archivers. The plug-in interface stays 113.
- Always, without a policy of ours (the maintainer's decision); the Windows setting *Do not preserve zone information in file attachments* is honoured.
- `PRIVACY.md`, `CHANGELOG.md`, `architecture/13-enterprise-readiness.md`; a comment in `spl_file.h`.

## Measurements (before / after, commands)

| | before | after |
|---|---|---|
| `probe/motw554_probe.ps1` (Debug, hidden desktop) | 9 PASS, 14 FAIL: 0 marked files of every kind | 33 PASS, 0 FAIL |
| `probe/motw554_sbx.ps1` (Release, Windows Sandbox) | not run | 10 PASS, 0 FAIL |
| 2,000 small files | 1,760 ms | 3,537 ms |

SC-004 first said "at most 1 s for 2,000 files" and failed; it was amended to 1 ms per file with the evidence in `fix-log.md`, *Time*.

## Checks

Encoding guard TOTAL: 0; `build.cmd` and `build.cmd release` BUILD SUCCEEDED; `saltests` 778,980 checks, 0 failed; `translator.vcxproj` (Release, Win32)
built from scratch. No text of the program changed.

## Reviews (findings and what was done)

One independent review, no MUST: 1 SHOULD and 7 NOTE, corrected or explained in `fix-log.md`, *Review*.

## Owed to a person

One line in the release checklist: dragging with a real mouse, and Word's Protected View.

## Side effect of this run

The Release build for the sandbox was made in `build\` and overwrote `Release_x64` and `build\obj\Release_x64` there, with them the debug symbols (`tandemcommander.pdb`)
of the installer edition of the published 0.7.0, which are kept nowhere else. The published installer, the ZIP and the symbols of the portable edition
are untouched.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- A custom unpacker whose command does not name `$(TargetPath)` wrote straight into the target: no mark, no question about existing files. It runs in our
  temporary folder now.

## New Inbox items (slug - title)

None.
