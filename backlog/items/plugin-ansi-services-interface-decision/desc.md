---
title: Plug-in services get UTF-8 or wide variants beside the code-page ones
type: improvement
status: in-progress
severity: 4
area: plugin-api
source: review:068
who: agent
created: 2026-08-24
updated: 2026-12-22
verified: 2026-12-22 8e30da73b
effort: L
feature: 527
related: [geterrortext-utf8-contract, plug-in-interface-for-long-paths]
depends-on: []
reason: -
---

# Plug-in services get UTF-8 or wide variants beside the code-page ones

## Problem

Several services the core offers to plug-ins take or return text in the system code page, or mix it with
UTF-8. Letters the code page does not have are lost: a folder chosen by the user can come back as a
different one, and copied names or sizes can show wrong characters. The services cannot simply change,
because plug-ins built earlier rely on them (B-5).

## Evidence

Migrated from specs/NEXT-WORK.md §A item 19 (L401, L409) (at 7993914c). specs/069-finish-encoding-fixes/REMAINING-WORK.md §1 B-5; specs/068-encoding-regression-review/REMAINING-WORK.md; specs/170-install-path-unicode/fix-log.md ("Left on purpose: `EnumInstalledModules` ... an interface question, B-5"); specs/171-install-path-rest/fix-log.md *Left*. Plug-in API: architecture/06, the append-only ABI rule.

Measured at f48b4167 (text search for calls through the interface, in all plug-ins of the tree):

| Service | Newer variant | Called by |
|---|---|---|
| `GetTargetDirectory` | none; the result is converted with loss (`src/zip.cpp`) | FTP, Automation (off), sample |
| `SafeGetOpenFileName`, `SafeGetSaveFileName` | only the helper `SplGetFileNameU8` in `splfiledlg.h` | Registry Editor, ZIP, shared code, plug-ins that are off |
| `CopyTextToClipboard` | `CopyTextToClipboardW` exists | Checksum, DB Viewer, File Comparator, PictView, plug-ins that are off |
| `PrintDiskSize`, `PrintTimeLeft` | none; code-page words mixed with UTF-8 separators | FTP (27 calls), DB Viewer, Undelete |
| `ExpandPluralFilesDirs`, `ExpandPluralBytesFilesDirs` | none; mixed in the same way | Renamer, FTP, Registry Editor |
| `EnumConversionTables`, `GetConversionTable`, `GetWindowsCodePage`, `RecognizeFileType` | none; table names are saved by plug-ins | Code Viewer, DB Viewer, File Comparator, UnMIME (off) |
| `EnumInstalledModules` | none; `MAX_PATH` buffer | CheckVer (off), sample |
| `LoadStr` | `LoadStrW` exists | not counted |

The calls were counted, not judged: some may pass only ASCII text.

## Expected

- Each service in *Evidence* has a variant in UTF-8 or UTF-16 added at the end of the interface, or a
  recorded reason why none is needed (a wide one exists already, the text is always ASCII).
- The shipped plug-ins use the new variants. Plug-ins that are off and the sample plug-ins are moved too,
  so that the sources show the right way.
- The old services keep their place, signature and behaviour. A plug-in built for an older interface
  version loads and works as before; tested with one built before the change.
- Names of conversion tables that plug-ins have already saved are still recognised.
- The contract is in `specs/NNN-*/contracts/`, the version in `spl_vers.h`, and the SDK headers and
  `architecture/06` state the encoding of every old and new service.

## Decisions

- Option B: append new UTF-8 or wide variants beside the old code-page services and move our plug-ins over step by step; the old services stay unchanged and older plug-ins keep working - the complete solution is wanted although it is the most work (2026-12-20)
- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20)
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Approach

1. List every plug-in service with text in or out and its encoding (start from *Evidence* and
   `specs/068-encoding-regression-review/findings/P5.md`), then write the contract and have it reviewed
   independently before any code.
2. Add the new variants in one interface version. Prefer UTF-8 where the plug-in works with the core's
   names, UTF-16 where the text goes straight to Windows. Pass the buffer size; a text that does not fit
   is refused, never cut.
3. Move the plug-ins one after another, each with a check with letters outside the code page. Suggested
   order by use: FTP, DB Viewer, File Comparator, Registry Editor, then the rest.
4. Mark the old services in the headers as kept for older plug-ins; new code in the tree must not call
   them, and a check fails when it does.

If the whole does not fit one run, the first run delivers the contract, the new variants and FTP; the
remaining plug-ins go to a new item.

## Notes

RW069 §1 B-5 is the same entry. *Question*, *Options* and *Recommendation* below are kept as the record of
the decision. The slug keeps the word "decision" because slugs never change.

- The SDK statement for `GetErrorText` (B-3) is the parked item `geterrortext-utf8-contract`; the review
  of the SDK headers here can settle it as well.
- Places in the core at f48b4167: `src/zip.cpp` (`GetTargetDirectory`), `src/salamdr6.cpp`
  (`SafeGetOpenFileName`, `SafeGetSaveFileName`), `src/plugins2.cpp:3557, 3576`
  (`EnumInstalledModules`). The old services stay, so these are lasting marked exceptions of
  `forbid-code-page-windows-file-calls-in-the-core`.
- `plug-in-interface-for-long-paths` follows this item and uses the rules of its contract.

## Question

Should the frozen code-page plug-in services (B-5, including `EnumInstalledModules` and the conversion-table names) get UTF-8 / wide variants appended to the interface, or stay as they are?

## Options

A - keep them frozen; record per service why the code-page form is harmless or accepted. B - append UTF-8 / wide variants (append-only ABI; older plug-ins keep the old ones) and move the shipped plug-ins over, service by service. C - only `EnumInstalledModules` (install-path chain) now, the rest later.

## Recommendation

None recorded in the source. C is the smallest step that closes the install-path chain; B is the full answer and an interface change per service.

## Log

- 2026-10-17 — migrated from specs/NEXT-WORK.md §A (code work) (feature 242)
- 2026-10-17 — migration review N8: a decision is answered by a person
- 2026-10-17 — migration review N3: migration remark replaced by a cross-reference
- 2026-12-20 — extended after the check of the fork comparison, 2026-12-20
- 2026-12-20 — maintainer decision 2026-12-20: option B - append new UTF-8 or wide variants beside the old code-page services and move our plug-ins over step by step; the old services stay unchanged and older plug-ins keep working - the complete solution is wanted although it is the most work
- 2026-12-20 — set type=improvement, who=agent
- 2026-12-20 — decision converted to work; severity 3 -> 4: names and texts are damaged for some users, the work is wanted whole
- 2026-12-20 — rewritten for option B
- 2026-12-20 — rewritten for option B
- 2026-12-20 — rewritten for option B
- 2026-12-20 — services and their users listed
- 2026-12-20 — notes brought in line with the decision
- 2026-12-20 — maintainer decision 2026-12-20 recorded: lengths follow Windows
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-21 — related item forbid-code-page-windows-file-calls-in-the-core done in feature 520
- 2026-12-21 — related item forbid-code-page-windows-file-calls-in-plug-ins done in feature 521
- 2026-12-22 — verified at 8e30da73b: no UTF-8 or wide variant of the listed services at 8e30da73b; shipped plug-ins still call the code-page ones (text search and reading)
- 2026-12-22 — run started, feature 527
