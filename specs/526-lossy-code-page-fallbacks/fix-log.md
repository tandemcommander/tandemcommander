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
| list for an external archiver (`PackListName`) | a UTF-8 name the OEM code page lacks was read as code-page text: another name | refused, with the name and Windows' text for the reason |
| icons, shell names, junctions, drive type, shortcuts (`geticon`, `shellib`, `salamdr2`, `salshelllink.h`, `fileswn1`, `shiconov`, `codetbl`) | low memory or a small buffer = the UTF-8 name read as code-page text | `SalLegacyToW` / `SalLegacyToWAlloc`: only bytes that are not UTF-8 are read so |
| texts (`packac`, `dialogs`, `mainwnd3`) | too long = mojibake; help error in the code page | cut at a whole character; UTF-8 |
| dragged text, CF_TEXT (`shellib.cpp`) | the bytes of UTF-8 | code-page text |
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
- `build.cmd`: BUILD SUCCEEDED. saltests: 662,590 checks, 0 failed (new: `cp526_tests.inc`).
- `check_lines.py`: 222 lines, 222 sorted, 0 differences.

## After

- `probe/cp526_sbx.ps1` on the Release build of 989db5f73 (`probe/result_after.txt`): 10 PASS, 0 FAIL. STREAM shows each name,
  STREAM-MANY 200 of 200 (0 before), COMSPEC runs the shell in the folder with Czech and Chinese letters, POLICY refuses,
  COMSPEC-NONE says that COMSPEC was not found, COMSPEC-LONG is refused with Windows' text. SHARE and STREAM-ZONE as before.
- `build.cmd full release`: BUILD SUCCEEDED.
- By reading and unit checks only: server links (the Network plug-in is off), an archiver with a code-page list
  (none is on the machine), the paths taken when memory is low, the drag of text, PictView's message.

## Process notes

- `tasks.md` was written directly from the plan, not through the speckit-tasks skill. The coverage was checked by hand:
  FR-001 to FR-010 each have a task, no contradiction found.
- `agy` was out of quota (429); `codex` was asked for a second read.
