# Fix log - 526-lossy-code-page-fallbacks

## Before (55acc26d1)

- `probe/cp526_sbx.ps1` in Windows Sandbox on the Release build (`probe/result_before.txt`): FAIL STREAM, STREAM-MANY,
  COMSPEC, POLICY; PASS STREAM-ZONE, SHARE, COMSPEC-A, LIMIT. COMSPEC-NONE and COMSPEC-LONG were only recorded then:
  both gave "The parameter is incorrect" (87).
- The first run of the COMSPEC rows passed on the old build. Cause: "Reload Environment Variables" (on by default)
  replaces COMSPEC by the system's at the start, so the shell of the launcher was never used. The probe turns it off
  and checks which cmd.exe runs. A user meets the defect when the system's own COMSPEC has such a path, or with the
  reload off.
- POLICY was not in the item: with a space in the shell's path the value was quoted before the "do not run" policy
  was asked, the policy compared `cmd.exe"` and let a forbidden shell run.
- `check_lines.py`-style count: 97 lines with CP_ACP / GetACP in `src/*.cpp|*.h`; the item counted 181 at f48b4167
  (520 to 525 removed the rest).
- By reading: the overlay icons of `shiconov.cpp` (266, 1029) were fixed by 520, the icon path in `geticon.cpp` by
  520 and 525. What was left there is in the table below.

## What was changed

| Site | Before | Now |
|---|---|---|
| streams question (`fileswn6.cpp`, `dialogs6.cpp`) | names in the code page, list ended at 5,000 bytes; names that could not be read = no question, the streams were lost | UTF-8, all names (`salstreamlist.h`); unreadable names = the question with the error text |
| typed command (`editwnd.cpp`) | COMSPEC by the A call; limit counted in bytes; no COMSPEC = "The parameter is incorrect" | `SalGetEnvVarU8`, UTF-16 units (`salcomspec.h`); "Environment variable COMSPEC was not found" |
| server link (`GetSHObjectName`) | CP_ACP, cut at MAX_PATH | UTF-8, whole or refused (`salshellname.h`) |
| shares (`shares.cpp`, `DeleteShare`) | CP_ACP when the UTF-8 form was over 780 bytes; computer name by the A call; a share without a remark pointer was dropped | heap names, `GetComputerNameW` |
| list for an external archiver (`PackListName`, `salpacklist.h`) | a UTF-8 name the console code page lacks was read as code-page text: another name; an "ANSI" list held the bytes of UTF-8 | exact in the console or the Windows code page, or refused with the name and Windows' text for the reason; the source folder is never a reason to refuse |
| icons, shell names, junctions, drive type, shortcuts (`geticon`, `shellib`, `salamdr2`, `salshelllink.h`, `fileswn1`, `shiconov`, `codetbl`) | low memory or a small buffer = the UTF-8 name read as code-page text | `SalLegacyToW` / `SalLegacyToWAlloc`: only bytes that are not UTF-8 are read so |
| texts (`packac`, `dialogs`, `mainwnd3`) | too long = mojibake; help error in the code page | cut at a whole character; UTF-8 |
| dragged path, CF_TEXT (`shellib.cpp`) | the bytes of UTF-8 | code-page text (a selection of the viewer stays the bytes of the file) |
| PictView, "cannot load exif.dll" | path in the code page | UTF-8 |

## Findings fixed on the way (severity 5 or less)

- The policy and the quoted shell (POLICY row): severity 5.
- CF_TEXT with UTF-8 bytes; the leak of the remaining stream names after the list was full; the help error text.
- The shared display conversion `SalTextToWDisplayAlloc` read valid UTF-8 as code-page text when memory was low.

## Decisions while working

- The refused archiver name needs no new UI string: `IDS_PACKERR_GENERAL` with Windows' text of
  ERROR_NO_UNICODE_TRANSLATION. An unset COMSPEC uses `IDS_PACKERR_COMSPEC`. So no `.slt` refresh.
- One name the archiver cannot be given stops the whole operation. Before, the archiver got a wrong name, reported a
  missing file and packed the rest. Kept strict: the item and the standing rule ask for a refusal.
- salopen.exe reads the UTF-8 name of the core as code-page text, but the build does not produce it: noted only.
- `tools/path_buffers.tsv`: 5 entries removed (the buffers are gone).

## Checks

- `tools/check_encoding.py --strict`: TOTAL 0. `check_cp_calls.py`: OK. `check_path_buffers.py`: OK after the 5 removals.
- `build.cmd`: BUILD SUCCEEDED. saltests: 662,604 checks, 0 failed (new: `cp526_tests.inc`).
- `check_lines.py`: 225 lines, 225 sorted, 0 differences.

## After

- `probe/cp526_sbx.ps1` on the Release build of 989db5f73 (`probe/result_after.txt`): 10 PASS, 0 FAIL. STREAM shows each name,
  STREAM-MANY 200 of 200 (0 before), COMSPEC runs the shell in the folder with Czech and Chinese letters, POLICY refuses,
  COMSPEC-NONE says that COMSPEC was not found, COMSPEC-LONG is refused with a message. SHARE and STREAM-ZONE as before.
- `build.cmd full release`: BUILD SUCCEEDED.
- The final build (c81ee2f94, `probe/result_after.txt`): 14 PASS, 0 FAIL, with the four PACK rows (cmd.exe as a custom packer).
  Controls: PACK-DIR and PACK-ANSI fail at 989db5f73, PACK-EMPTY fails at a1dfa5e55. COMSPEC-LONG now says "The path
  specified is too long".
- By reading and unit checks only: server links (the Network plug-in is off), the paths taken when memory is low, the drag of text, PictView's message.

## Process notes

- `tasks.md` was written directly from the plan, not through the speckit-tasks skill. The coverage was checked by hand:
  FR-001 to FR-010 each have a task, no contradiction found.
- `agy` was out of quota (429); `codex` was asked for a second read.

## Review

**Round 1** (independent agent, on 989db5f73): 2 MUST, 4 SHOULD, 5 NOTE. `codex` (outside, by reading only) found M1 too.

| Finding | Done |
|---|---|
| M1 a file with an ordinary name could not be packed from a folder the console code page lacks (a regression of this feature) | fixed: the folder only gives a length (`SalPackListFolderLen`); row PACK-DIR |
| M2 an "ANSI" list held UTF-8 bytes (older than 526) | fixed: exact or refused; row PACK-ANSI |
| S1 the recommendation denied the loss in `SalU8ToACP` | corrected; the row is of the kind `name`, the item exists |
| S2 `AddUnicodeToClipboard`: Copy of the viewer gives bytes of a file | table and recommendation corrected |
| S3 no test of the refusal | `TestPackList526`, rows PACK-DIR, PACK-NAME, PACK-ANSI |
| S4 SHARE passes on the old build too | true: long shares, `DeleteShare` and the computer name are proven by reading only; said in the closing report |
| N1 the low-memory branches have no check | accepted, no way to make them fail in saltests |
| N2, N3, N4 | fixed (the error is exact now, comments, plan) |
| N5 wrong names in the `function` column | accepted: the key of the table is file and text |

From `codex`, each checked in the code:

| Finding | Done |
|---|---|
| the streams question could not be opened (`Execute()` = -1): the operation went on | fixed: cancel; also the question about unreadable streams |
| a selection dragged from the viewer whose bytes are valid UTF-8 was changed (a regression of this feature) | fixed: `CTextDataObject` is told what its text is |
| low memory: the UTF-8 bytes went out as CF_TEXT | fixed: the format is refused |
| COMSPEC longer after "Reload Environment Variables": the limit of the edit line is the old one | fixed: asked again when the command runs |
| `S_FALSE` of an icon handler leaves the icon location unset | fixed: starts empty |
| `DidAlloc` = -1 leaked the name | fixed |
| moving a folder into an existing one loses the folder's own streams | Inbox, severity 7: `move-into-an-existing-folder-loses-the-folder-streams` (older than 526) |

**Round 2** (independent agent, on a1dfa5e55): no MUST, 1 SHOULD, 5 NOTE.

| Finding | Done |
|---|---|
| S1 (4) an empty folder with a letter the console code page lacks stopped the whole pack, though a folder is not written to the list (a regression of this feature) | fixed: a folder's name is not converted (`pack1.cpp`, `pack2.cpp`); row PACK-EMPTY |
| N1 (3) a custom packer marked "ANSI" that in fact read UTF-8 (7-Zip without `-scsWIN`) worked by accident and now reports an error | accepted: the box says code page; said in the closing report |
| N2 (2) the walk through a converted root goes byte by byte (a Japanese code page) | accepted: not reachable, only the built-in tables pass a root and they use UTF-16 |
| N3, N4 (1) the record is older than the last commit | this section and `probe/result_after.txt` of the final build |
| N5 (2) other questions of the same functions that cannot open | outside the item, low memory only; not changed |
