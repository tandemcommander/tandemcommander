# Fix log - 486 Registry Editor Export never loses the file it replaces

Backlog item `registry-editor-export-deletes-the-old-file-before-the-new` (severity 7, data-safety,
source review:474). No maintainer decisions.

## Measured first (main d2166cae, 2026-12-14)

Account: administrator with UAC, the program at medium integrity.

### The tools, started like the plug-in starts them

Scripts in `%TEMP%\tcm_regexport\` (CreateProcessW, `SW_HIDE`, `CREATE_NEW_CONSOLE` as for a GUI
parent, `CREATE_DEFAULT_ERROR_MODE | NORMAL_PRIORITY_CLASS`):

| Case | Result |
|---|---|
| `reg.exe EXPORT <key> <existing file>` (no `/y`) | HANG at its hidden overwrite prompt (killed after 8 s), file unchanged |
| same with `/y` | exit 0, overwritten |
| missing key, existing file, `/y` | exit 1, file unchanged |
| missing key, new file | exit 1, no file |
| missing target folder | exit 1 |
| `regedit.exe /e <file>` (whole registry) and `/e <file> <key>` | CreateProcessW error 740 (elevation required) |
| key `Quote"Key`, argument unescaped (today) | exit 1, no file |
| key `Quote"Key`, escaped `\"` | exit 0, the export holds `[...\Quote"Key]` |
| key `Inj" /y "` unescaped / escaped | exit 1 (argument list changed) / exit 0 exported |
| key `Slash/y` | exit 0 |
| subkey denying read (ACL) | reg.exe skips it silently, exit 0 |
| regedit `/e` whole registry with `__COMPAT_LAYER=RunAsInvoker` | exit 0 in 19 s, 748 MB |
| same, missing key | exit 0, NO file |
| same, missing folder | regedit waits on its own error box (killed after 30 s) |
| same, existing target | exit 0, overwritten silently |

### The defect, end to end (hidden-desktop probe)

`probe/regexport486_probe.ps1` on the HEAD Debug build (`result_before.txt`): **4 PASS / 4 FAIL**.
PASS: NEW, REPLACE, ANSWER-NO, READONLY. FAIL, each with the target **gone** after *Yes*:

- KEY-GONE (key deleted while the question is shown): "There was an error while exporting registry
  data." + an unrelated system text ("The system cannot find the file specified" - a stale last error);
- QUOTE (`Quote"Key`): the same message;
- NO-CREATE (the folder denies creating files, allows deleting): the same message;
- WHOLE (`reg:\`): "Unable to start regedit.exe. The requested operation requires elevation."

`BL verify` recorded it on main's item (committed with the start).

## Decisions (spec Clarifications)

Temporary `tcrXXXX.tmp` reserved next to the target, `reg.exe ... /y`, success = exit 0 and a
non-empty file, `SalReplaceWithTempW` (105) with the link followed (399), escaping by the
CommandLineToArgvW rules, `regedit.exe` with RunAsInvoker (finding on the way, severity 5),
refuse a missing tool folder and a too long command line, one new string for the kept temporary
file, `PRIVACY.md` paragraph.

## Implementation

- `src/common/salregexport.h` (new, header-only): `SalRegExportAppendArg` (CommandLineToArgvW
  quoting), `SalRegExportBuildCommand` (`reg.exe ... EXPORT "<key>" "<tmp>" /y` / `regedit.exe /e
  "<tmp>"`; refuses an empty tool folder, an empty key or file, a line over 32,766 characters),
  `SalRegExportEnvWithVar` (a copy of the environment block with one variable set),
  `SalRegExportSucceeded` (exit 0 and a non-empty file).
- `src/plugins/regedt/export.cpp`: `ExportKey` no longer deletes the target after *Yes*; it
  resolves a file symbolic link (`SalReplaceTargetOfLinkW`), reserves `tcrXXXX.tmp` next to the
  (resolved) target (`SalCreateTempNextToW`), runs the tool (`RunExportTool`: tool folder or
  refuse, command line or refuse, RunAsInvoker environment for regedit, wait, exit code + size),
  then `SalReplaceWithTempW(target, tmp, existed, TRUE)`; the temporary file is deleted on every
  failure except `srrLeftAtTemp` (kept, named by the new `IDS_EXPORTLEFTAT`). Errors carry an
  explicit reason (`ErrorL`), the stale last error is gone. Returns TRUE only on success (both
  callers, `fs3.cpp` and `menu.cpp`, ignore the value - no behaviour change there). The path
  conversion is `SplU8ToWAlloc` (refuses invalid UTF-8 with "bad path" instead of a lossy copy).
- `IDS_EXPORTLEFTAT` = 1166 in `regedt.rh2` (string bundle 72, 1152-1167, already used - rule 084),
  text in `lang/lang.rc2`. (tasks.md said `lang.rh`: the plug-in's string ids live in `regedt.rh2`.)
- Help `using_export.htm`: a section *Replacing an existing file* (the temporary file, a failed
  export keeps the file, the whole registry with the user's own rights).
- `PRIVACY.md` *Temporary files*: the Registry Editor export paragraph.

## Checks

- `.\build.cmd` -> BUILD SUCCEEDED (exit 0); `.\build.cmd full` -> BUILD SUCCEEDED (exit 0).
- `saltests.exe` -> `saltests: 659014 checks, 0 failed` (`TestRegExport486`: 11 hostile key names
  round-tripped through `CommandLineToArgvW`, the pre-486 command line as a negative control
  (`Quote"Key` and `Inj" /y "` split, a plain key fine), exact forms, refusals incl. the length
  limit at exactly 32,766 / 32,767, environment replace / append / `=C:` kept / exact name only,
  the success rule).
- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- Probe after (`result_after.txt`): **8 PASS / 0 FAIL** - NEW, REPLACE, ANSWER-NO, READONLY,
  KEY-GONE (old file kept, "There was an error while exporting registry data." without a stray
  system text), QUOTE (the export holds `[...\Quote"Key]`), NO-CREATE (old file kept, message
  with "Access is denied"), WHOLE (748,179,172 bytes, no message); no `tcr*.tmp` left in any row;
  registry restored identical. Before (HEAD build, `result_before.txt`): 4 / 4.
- Probe fix on the way: the first "after" run showed WHOLE as FAIL with the temporary file still
  growing - the probe took the main window (blocked in the export's wait, the wait window not shown
  on the hidden desktop) for idle and checked after 2 s. `Serve-Export` now treats a main window
  that does not answer a 500 ms WM_NULL as busy. That change only waits longer; the before run's
  failures (target gone at once, 740 at start) do not depend on it.

## Translations

- Step 0: one new entry, `STRINGTABLE` id 1166 (`IDS_EXPORTLEFTAT`); no changed entries; the
  module had no `english_fallback` rows.
- `build_langs.cmd --export-templates --module regedt`; dry run: 1 unique gap per language,
  ~126 chars each (8 languages); merge `--budget 4016 --formality prefer_more`:
  `DeepL characters sent this run: 1,064`, validation failures 0.
- Read back (de, fr, nl, es formal - no du / tu / je / tu; `%s` kept; "Registrierungsdaten" /
  "registru" as the module's existing texts): no pins needed.
- `python -m translate.slt --verify` -> round-trip byte-exact for every file (306 files).
- Layout drift: none committed - the diff is one row per `.slt` / `.origin` (16 files, +16 lines).

## Findings fixed on the way

- Whole-registry export never worked for an administrator with UAC (CreateProcess 740) - severity 5
  (a function does not work, a workaround exists): `regedit.exe` started with RunAsInvoker.
- Every export failure message carried an unrelated system text (stale `GetLastError`) - severity 2:
  explicit error codes.
- A key name holding `"` could not be exported (and changed reg.exe's arguments) - part of the item.

## Review

### Review 1 (refute-first agent, 2026-12-14)

No MUST. Re-ran the probe on its own build: 8 / 0; saltests 659,014 / 0; encoding 0. Test mutants
(compiled `regexport486_tests.inc` alone against changed headers): unchanged 114 / 0; backslashes
before a quote not doubled -> 2 fail; success rule without the size -> 1 fails.

- SHOULD 1 (fixed, severity 4: a function stopped working, no loss): an export to a path typed with
  forward slashes (`C:/.../x.reg`) always failed - `SalBuildTempNextToW` finds the folder only by
  `\`, so the temporary file was the bare `tcrXXXX.tmp` in the process's current folder (System32:
  access denied). Before 486 reg.exe took the path as it is (reviewer measured exit 0). Reviewer's
  rows R-SLASH-NEW / R-SLASH-OLD failed on the pre-review build. Fix: `ExportFullPathAlloc`
  (`GetFullPathNameW` after the UTF-8 conversion) - also a relative name now resolves to the full
  path before the temporary file is made. Probe rows SLASH-NEW and SLASH-OLD added:
  `result_after_review1.txt` **10 PASS / 0 FAIL**. Build OK, saltests 659,014 / 0.
- NOTE (fixed): the panel refresh after an export through a file symbolic link named only the
  link's folder - now the real file's folder is announced too.
- NOTE (person check): the symbolic-link path is not driven end to end (creating a link needs
  administrator rights or Developer Mode here); the helpers are feature 399's (saltests). A line of
  the release checklist.
- NOTE (limit, no change): a tool ending with exit 0 after a partial write (a full disk) would still
  replace the target - not measured, no worse than before, the item asks for exit code and size.
- NOTE (limit, no change): a target path near 259 characters with a short name can now be refused
  (the temporary name has 11 characters) without LongPathsEnabled - it fails safe with the message.

### Review 2 (refute-first agent, 2026-12-14)

No MUST. Build up to date, saltests 659,014 / 0, encoding 0; its own probe copy with extra rows on
HEAD 11 / 0 (UNC `\\localhost\C$\...` new and over a file, `//localhost/C$/...`, `...\nosub\..\.\dd.reg`);
negative control: `regedt.spl` of 91de0e00 (before review 1) fails SLASH-NEW, SLASH-OLD and the
forward-slash UNC row - the rows tell the fixed code from the old.

- SHOULD 1 (fixed, severity 3): the new `IDS_EXPORTLEFTAT` used `%s` with a UTF-8 path; `ErrorHelper`
  formats into the code-page template, so with a translated (non-ASCII) template a non-ASCII path
  came out garbled. Now `%ls` with the wide temporary path (the wide-insert route of feature 129,
  `SalWideInsertsUsed` -> `ErrorHelperWide`). The English text changed (`%s` -> `%ls`): the 8
  `.origin` keys `STRINGTABLE:11:1166` set to `english_fallback`, dry run 1 gap per language (~127
  chars), merge `--budget 4016`: `DeepL characters sent this run: 1,072`, validation failures 0;
  every row has `%ls`, formal register; `.origin` back to `machine`; `slt --verify` byte-exact;
  `.\build.cmd full` BUILD SUCCEEDED. Not driven: reaching `srrLeftAtTemp` needs the target to vanish
  between the export and the replace (checked by reading).
- NOTE 1 (fixed, severity 2): the existence check (`SalGetFileAttributes(file)`, `\\?\` form keeps a
  trailing dot / space) and the replace (`GetFullPathNameW` drops it) could see different files -
  `tdot.reg.` over `tdot.reg`: no question, the export ran, then "Cannot replace existing file" (old
  file kept); a literal `lit.reg.` next to `lit.reg`: the question asked about one, *Yes* replaced the
  other. Now the existence check is `GetFileAttributesW` on the full path and the question shows the
  full path (UTF-8 of it). Probe row DOT added.
- NOTE 2 (fixed, severity 1, pre-existing): the panel refresh used the name as typed (no folder for
  `/` or relative names) - now the full path's folder.
- Probe row UNICODE added (a non-ASCII target name over an existing file; the reviewer could not run
  it - an installed Tandem Commander was running at that moment).
- After the fixes: build OK, saltests 659,014 / 0, encoding 0, probe `result_after_review2.txt`
  **12 PASS / 0 FAIL** (DOT, UNICODE pass), registry restored identical.

### Review 3 (refute-first agent, 2026-12-14)

No MUST, no SHOULD. Re-ran: build up to date, saltests 659,014 / 0, encoding 0, full probe on HEAD
12 / 0; negative control: `regedt.spl` of 586a7a42 (before review 2) swapped into a copy of the build -
DOT fails exactly as predicted (no question, "Cannot replace existing file", old file kept), HEAD
passes it; UNICODE passes on both (a regression guard). Extra measurements: reg.exe with a key name
starting or ending with `"` exports correctly; `ReplaceFileW` onto a hidden / system target succeeds
and keeps the attributes. Four NOTEs, severity 1-3 - by the maintainer's rule for a round with only
severity 1-3 findings, not fixed: Inbox item
`registry-editor-export-small-leftovers-of-review-486-link` (the link case missing from the
PRIVACY / help wording, `Error(IDS_FILENAMEISDIR)` with a stale system text, the probe not reading
the question's file name, the reserve-then-write window of the temporary name).

## Owed to a person

- One line added to `manual-checks-owed-before-the-next-release`: Export onto a file symbolic link
  (creating a link needs administrator rights or Developer Mode - not driven on the hidden desktop).
