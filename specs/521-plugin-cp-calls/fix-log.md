# Fix log - 521 plugin code-page calls

Backlog item `forbid-code-page-windows-file-calls-in-plug-ins`. Stop limits of this batch: ten
attempts / ten review rounds (CLAUDE.local.md, the item's procedure decisions).

## Measurement before (main 4fb089cbe)

- No plug-in source or project includes `salnocpcalls.h`; `tools/check_cp_calls.py` scans the core only.
- Text scan (guard's names + un-suffixed macros, call-shaped) over the shipped plug-ins: about 280 uses.
- Compiler (branch, guard appended to the 21 shipped plug-ins' `precomp.h`, `build.cmd` Debug x64,
  the list kept in evidence): **183 distinct C4995 sites**, list
  `evidence/c4995_debug_before.txt` (per plug-in in `research.md` R3). Lower bound: plug-ins whose
  precompiled header failed (undelete `library/os.h`, diskmap headers) did not compile further.

## Work

Followed the plan's D1-D4. In order:

1. **The guard** (T001): the 21 shipped plug-ins' `precomp.h` end with
   `#include ".../common/salnocpcalls.h"` (committed with the plan). PictView's `wiawrap.cpp` included
   `<atlbase.h>` after the precompiled header - 98 C4995 in ATL's own headers; `<comdef.h>` and
   `<atlbase.h>` (with `_ATL_ALLOW_CHAR_UNSIGNED` for `/J`) moved into PictView's `precomp.h` (x64
   only, where WIA is used), before the guard and before the `new` macro.
2. **The Debug handle tracker** (T002, `src/plugins/shared/mhandles.*`): its 30 twins of code-page
   functions are marked (as `src/common/handles.cpp`), every caller is refused at its own line;
   new wide twins `LoadLibraryW`, `LoadLibraryExW`, `LoadImageW` so a converted caller keeps the
   tracking in Debug.
3. **Names that collide with listed functions** (a member or local function is a use of the
   deprecated name): renamed - viewers' `OpenFile` (CodeView, MD View -> `OpenViewedFile`, DB Viewer
   -> `OpenDataFile`, FTP -> `OpenFTPFile`, PictView -> `OpenImageFile`), the free `GetOpenFileName`
   of Registry Editor, Renamer and `shared/lukas` -> `AskForFileName`, Checksum's `GetSaveFileName`
   -> `AskSaveFileName`, `CResEdit::BeginUpdateResource` -> `BeginResourceUpdate` (now takes the
   wide name), Renamer's `MoveFile` / `CopyFile` -> `MoveOneFile` / `CopyOneFile`, Undelete's
   `CopyFile` -> `CopyRecordToFile`, Portables' `CWpdObjects::CreateFile` -> `CreateObjectFile`,
   Registry Editor's own `PathAppend(WCHAR*, WCHAR*, int)` -> `KeyPathAppend` (flagged by the
   check's shlwapi rule). The plug-in interface's `GetDiskFreeSpace` method (renamed to
   `GetDiskFreeSpaceA` by the SDK's macro) cannot be renamed (ABI): its 3 calls are marked.
4. **ASCII-only places -> the wide function with the same argument** (FR-008): `LoadImage` of a
   resource (`MAKEINTRESOURCEW`, the `IDI_WARNING` icon) in 7-Zip, CodeView, DB Viewer, Disk Map,
   File Comparator, Folders, FTP, Git Client, Checksum, MD View, PictView, Registry Editor, Renamer,
   SFTP, Undelete, UnISO, ZIP; system DLLs (`LoadLibraryW(L"...")` / `LoadLibraryExW`,
   `GetModuleHandleW`) in File Comparator, fcremote, FTP, Registry Editor, Renamer, Undelete, ZIP;
   the drive-count `DragQueryFile` queries (`DragQueryFileW`, count only) in DB Viewer, File
   Comparator, PictView; drive roots (`GetDriveTypeW`, `GetDiskFreeSpaceW`, `GetLogicalDriveStringsW`,
   the `\\.\X:` and `\\.\VWIN32` devices) in ZIP and Undelete; Windows folders
   (`GetWindowsDirectoryW`, `GetSystemDirectoryW`, `SHGetFileInfoW`) in Registry Editor, Renamer and
   Undelete; `ShellExecuteExW` with the wide verb in Folders and Registry Editor.
5. **Places that pass a user's or the program's name** (FR-002/FR-003):
   - FTP `ssl.cpp`: the program folder for the OpenSSL libraries came from `GetModuleFileNameA`
     (`?` for a letter outside the code page - the libraries were not found and FTPS failed); now
     `SplGetModuleFileNameU8` (new in `splunicode.h`, refuses a name that does not fit) and
     `LoadLibraryW` of the UTF-8 name; the log lines are cut at a whole letter.
   - ZIP: the self-extractor's icon change opened the archive with the code-page `CreateFile` and
     refused a name outside the code page; now `CResEdit` takes the wide name. The SFX settings
     Import / Export used the code-page file dialog (a name outside the code page came back
     best-fit or with `?`); now `SplGetFileNameU8`. `prevsfx.cpp` shows the current folder and opens
     the link with the wide functions.
   - Checksum `SafeOpenCreateFile` and PE Viewer `MapFileToMemory`: the `CreateFileA` fallback with
     the UTF-8 bytes after a refused conversion is removed (fails with `ERROR_INVALID_NAME`).
   - Portables: the configuration key from the wide module name; the extension of a UTF-8 item
     name found by its byte rule instead of the code-page `PathFindExtension`.
   - Disk Map `CCushionGraphics::LoadFromFile` takes a wide name (no caller).
6. **Sources outside the precompiled header and the helpers** (T005, T006): the guard is included by
   `mdview/remotefetch.cpp`, `fcremote/precomp.h` (also seen by `shared/lukas/messages.cpp` compiled
   there; fcremote's `LoadLibrary` / `GetModuleHandle` became wide), `askpass/tcgitaskpass.cpp`
   (Unicode build: nothing to convert), the four shell extension sources, `src/shellext/precomp.h`
   (seen by `src/common/lstrfix.c` there) and `src/shexreg.c` (compiled by the core and the shell
   extension; the core check no longer exempts it by name). The shell extension needs
   `src/plugins/shared` on its include path (`htmlhelp.h`). The 085 probe that compiles
   `remotefetch.cpp` alone got the same include folder.
7. **The shell extension**: 4 C4995 in `copyhook.c` - the copy hook compares the DROPFAKE / CLIPFAKE
   folder (code page by design, feature 069) with the name of `ICopyHookA` (code page) through
   `GetShortPathNameA`; both sides are code page, so the comparison moved into `CH_IsFakeDir` with 2
   marked calls (item `copy-hook-for-drag-out-of-archives`).
8. **The check** (T007, T008): `tools/check_cp_calls.py` finds the guarded projects from
   `salamand.sln` and `plugins.cfg`, scans their sources, the headers they include and every
   `src/plugins/shared` header with the full rules, checks the precompiled header includes the guard
   last and an opted-out source includes it, reports (exit 0) the off plug-ins with a text count,
   the vendored projects (7za, exif) and the projects not built in x64; `--list` covers them; 9 new
   self-test fixtures (54 checks); `--negative-control` also compiles the added call against the
   Checksum plug-in's precompiled header (Debug and Release).

## Exceptions that stay (T019, `python tools/check_cp_calls.py --list`)

36 in plug-in code (90 in all): 30 Debug handle tracker twins (`shared/mhandles.cpp`); 3 calls of the
plug-in interface's `GetDiskFreeSpace` method (FTP `dialogs7.cpp`, ZIP `add.cpp` x2 - not the
Windows function); File Comparator `controls.cpp` (the header text drawn by the code page only when
its UTF-8 conversion failed - names no file); the shell extension's 2 `GetShortPathNameA` (both
names are code page; `copy-hook-for-drag-out-of-archives`). None is a place that passes a user's
name to Windows in the code page: no Inbox item.

## Measurement after

- Compiler: `build.cmd` Debug x64 and `build.cmd release` (x64): 0 C4995, `BUILD SUCCEEDED`
  (`BUILD SUCCEEDED`, `check_cp_calls: OK`). The first Release build found fcremote's 2 sites
  the Debug build had not compiled yet (the guard was added to it later) - fixed.
- Shell extension, direct build (`MSBuild src\vcxproj\shellext\salextx64.vcxproj /t:Rebuild`, scratch
  `OPENSAL_BUILD_DIR`): Debug and Release compile and link with 0 C4995 (before the marks: 4). The
  Release post-build step (copy to `Debug_x86\utils`, signing) fails in a scratch folder - it is not
  part of this change.
- `python tools/check_cp_calls.py`: `OK (188 names listed, 24 guarded plug-in project(s), 90 marked
  exception(s))`; reports the 11 off plug-ins (0-30 call-shaped uses each) and the 9 projects not
  built in x64.
- `--negative-control` Debug and Release: core and Checksum - the added `CreateFile` and
  `::GetDriveTypeA` fail with C4995, the marked call compiles (6/6 PASS each).
- `--self-test`: 54 checks, 0 failed. `saltests`: 662,211 checks, 0 failed (new `TestModuleName521`).
- Encoding guard `--strict`: TOTAL 0.
- GUI probe `probe/cp521_probe.ps1` (hidden desktop, ACP 1250, Debug): F3 on Chinese / Czech names
  opens CodeView, MD View, DB Viewer and PictView; F5 packs a Chinese name into a ZIP in a Czech
  folder; every program exit clean with no handle-tracker message: 10 PASS / 0 FAIL / 3 NOT DRIVEN
  (FTPS from a program folder outside the code page, the SFX icon change and the SFX settings
  Export / Import - all three unreachable in the shipped build, see *Review*); registry restored and
  identical. Its first run used the fixture root
  `%TEMP%\tc521` - the run's own scratch folder, which it removed (build logs only); the root is now
  `%TEMP%\tc521probe`.

## Findings fixed on the way (severity 5 or less)

- `CResEdit::BeginUpdateResource` tested `!File` after `CreateFile` (which fails with
  `INVALID_HANDLE_VALUE`): a file that could not be opened went on to read headers from an invalid
  handle; now `INVALID_HANDLE_VALUE` -> FALSE (severity 3).
- FTP: FTPS failed when the program folder had a letter outside the code page (the OpenSSL
  libraries were looked for under a `?` path) - fixed by the conversion (severity 4 as code;
  unreachable in the shipped build, which has no OpenSSL libraries - review round 2).
- ZIP: the SFX icon change refused an archive name outside the code page; Export of the SFX
  settings used the best-fit code-page dialog (another existing file could be overwritten after its
  Yes) - fixed by the conversion (severity 5 as code; unreachable in the shipped build, which has no
  `.sfx` package - review round 1). The `CResEdit` finding above is on the same SFX path.

## Notes

- Maintainer decisions of the item (never split; ten attempts / ten reviews) are about the procedure:
  marked "not followed (procedure)" in the spec; the run was never close to either limit.
- Portable edition: only `salamand.vcxproj` differs between the editions; the plug-ins are the same
  projects, so the Debug / Release counts cover it.

## Review

### Second opinion (codex, read-only, 2026-12-21; agy was at its quota)

Input, checked in the code before acting (git status unchanged by the call):

1. ZIP `dialogs2.cpp`: the Unicode dialog accepts a name longer than `MAX_PATH` bytes, and the
   remembered folder was `lstrcpyn(LastExportPath, name, MAX_PATH)` + `CutDirectory` - a long path
   was cut, and Export notified the cut folder. **Confirmed, fixed** (`RememberExportFolder`: the
   folder is remembered only when it fits whole, the notification gets the whole folder).
2. `check_cp_calls.py`: a guard include in a `/* */` comment or inside `#if 0` passed the
   "precompiled header includes it last" rule. **Confirmed, fixed** (`active_includes`: includes
   the compiler reads, with their `#if` depth; the guard must be at depth 0; self-tests added).
3. The header closure skipped `.inc` files (`src/common/lstrfix.inc` in the shell extension).
   **Confirmed, fixed** (`.inc` scanned: `lstrfix.inc`, CodeView's `assets_table.inc`).
4. `::PathIsPrefixA(...)` and `GetProcAddress(h, "PathFileExistsA")` passed unmarked. **Confirmed,
   fixed** (the explicit A name of `PathIsPrefix` and the shlwapi A exports as string literals are
   findings; self-tests added). The rule is shared with the core: no new finding there.
5. Undelete `OS_GetLogicalDriveStrings`: the new allocation failure (and, before, a failure of
   `GetLogicalDriveStringsA`) returned 0 with the caller's buffer uninitialized, which
   `GetLocalDiskDrives` then walked. **Confirmed, fixed** (the buffer starts empty).

### Round 1 (independent agent, at 1d0974e80 / 2d8b03dac)

No MUST. SHOULD / NOTE, each checked and handled:

1. SHOULD: `src/Directory.Build.props` / `.targets` (imported by MSBuild into every project) were not
   read for a switch of C4995. **Fixed**: `project_files()` adds every `Directory.Build.props` /
   `.targets` of the repository root and under `src`; self-tests (a `DisableSpecificWarnings` 4995
   and a `/wd4995` in such files are found, a clean one is scanned) - 64 checks, 0 failed (severity 3).
2. SHOULD: the fixed findings have no test; the reviewer proposed a probe row that ticks *Create
   self-extracting archive* (id 104) for a Chinese archive name. **Measured, not drivable**: the
   option is enabled only when `Config.DefSfxFile` names a `.sfx` package (`dialogs.cpp`
   `if (!*Config->DefSfxFile) EnableWindow(..., FALSE)`; `CreateSFX` shows `IDS_NOSFXINSTALLED`;
   `ValidateDefSfxFile` empties the name when `plugins\zip\sfx\*.sfx` finds nothing), and no package
   ships: `build\tandemcommander\Release_x64\plugins\zip` and the installed program's `plugins\zip`
   hold `lang`, `zip.spl`, `zip2sfx` only (features 106 and 212 recorded the same: SFX unreachable,
   `selfextr.vcxproj` does not build). So the SFX rows are recorded as unreachable and are owed to
   nobody (they were "owed to a person" before - corrected in the probe and above); the conversions
   stay (they compile under the guard and keep the code right should a package ship).
3. SHOULD: the probe does not drive every conversion. The FTPS row stays NOT DRIVEN and becomes a line
   of the release checklist (step 8); the rest of the conversions are compile-proved by the guard.
4. NOTE: `portables/fx.cpp` had a comment line twice. **Fixed**.
5. NOTE: the Debug handle tracker's new `LoadLibraryW` / `LoadLibraryExW` twins do not pass the
   library name to `CheckCreate`. **Accepted**: `CheckCreate` shows `params` only in its Debug failure
   box, as code-page text; the wide name would have to go through a code-page conversion, which the
   encoding rules forbid. The box still names the call and the error.
6. NOTE: `htmlhelp.h` (included by the guard) uses `DWORD_PTR` - harmless in the x86 shell extension;
   PictView's ATL headers are now in its precompiled header for every x64 source - intended (they
   must come before the guard).

### Round 2 (independent agent, at ee74913ed)

1. **MUST**: DB Viewer's `csvlib.cpp` and `dbflib.cpp` are compiled without the precompiled header
   (`dbviewer.vcxproj` writes an empty `<PrecompiledHeader>` element - Visual Studio's "not using")
   and did not include the guard; the check read the empty element as "no setting" and took the
   project's "Use", so it passed. The reviewer compiled `dbflib.cpp` with an added `CreateFile` /
   `::DeleteFileA`: no C4995. No code-page call is in them today (CRT `fopen` only). **Fixed**: both
   include `salnocpcalls.h` (`csvlib.cpp` last; `dbflib.cpp` right after `splunicode.h`, before
   `DBFLib.h`, whose `BOOL` / `TRUE` / `FALSE` macros must not reach the system headers - the guard
   covers everything below it); `project_sources` reads an empty element as `NotUsing` (in a project
   default too), self-test fixture added (65 checks, 0 failed). Negative control: the two sources
   without the include -> the check fails with 2 findings (`compiled without the precompiled header
   and does not include salnocpcalls.h`); with it -> OK. The empty element elsewhere (7-Zip, TAR,
   Automation, the core) is on vendored or `dep` sources only (reviewer, from the tlogs).
2. SHOULD: the FTPS row cannot be done by a person either - `InitSSL` loads `utils\libeay32.dll` /
   `ssleay32.dll`, which do not ship (`Release_x64\utils` holds `sqlite.dll` only; `PRIVACY.md`: FTPS
   is not available; item `ftp-decide-on-the-dormant-openssl-1-0-ftps-code`). **Confirmed**: recorded as
   unreachable like the SFX rows; no line goes to the release checklist (supersedes round 1, item 3).
3. NOTE: code a precompiled header includes before the guard (an inline helper) is not refused - as in
   520's design. The reviewer scanned every header pulled in before the guard: declarations only, no
   call. **Accepted** (the text scan of the check covers every `src/plugins/shared` header and the
   headers the guarded sources include, so a listed call there is still a finding).
4. NOTE: the vendored `sqlite.vcxproj` (with `src/common/lstrfix.cpp`) was skipped without a report.
   **Fixed**: reported as vendored, `lstrfix.cpp` gets the core's text scan.
5. NOTE: PictView's ATL in every x64 source - harmless (as round 1).

Re-run by the reviewer: a negative control in 54 source folders of the 21 plug-ins (all refuse an
added call, a marked one compiles), `/W0`, `/w`, `/wd4995` do not switch the guard off, saltests
662,211 / 0, encoding guard 0, conversions read without further finding.

### Round 3 (independent agent, at 0b741ac0a)

1. **MUST**: Git Client lists 19 sources with a wildcard (`<ClCompile Include="..\gc*.cpp">`); the
   check took it as a literal path, found no such file and skipped it without a word - a
   `#pragma warning(disable : 4995)` in `gcops.cpp` turned the guard off with build and check green
   (the reviewer compiled it: exit 0). Nothing the check flags is in them today. **Fixed**: ClCompile
   items are parsed once (`project_items`): `;`-separated parts, `*` / `?` / `**` expanded relative to
   the project, and a part that names no file is a finding (also in the core project). Negative
   control: the pragma appended to `gcops.cpp` -> `gcops.cpp:1753: C4995 may only be suppressed by a
   marked line`, FAILED; restored -> OK. The reviewer's comparison of every source in the Release
   compile logs with the check's scan set (`%TEMP%\rv521\cmp.py`) now prints no difference.
2. SHOULD: the precompiled-header setting written as an attribute
   (`<ClCompile Include="x.cpp" PrecompiledHeader="NotUsing" />`) or as a self-closing element was not
   read. **Fixed** (`pch_values`: element, empty or self-closing element, attribute; any value but
   Use / Create counts as NotUsing - the safe reading).
3. NOTE: the project default took the last setting read, regardless of configuration and in the wrong
   order of project and sheets. **Fixed** the safe way: the default is Use only when every setting of
   the project and its sheets is Use / Create.
4. NOTE: `project_imports` follows one level; the only deeper import (`x64.props` -> `root.props`) has
   no compile settings and is scanned for a switch. **Accepted.**
5. NOTE: an include is taken for the guard by its name. **Fixed**: any other `salnocpcalls.h` under
   `src` is a finding (tested with a stub: 1 finding).
6. Re-checked by the reviewer: the round-2 DB Viewer fix (six non-PCH plug-in sources in the logs, all
   guarded); the C4005 `min` warning in `dbflib.cpp` is on main too (not new).

Self-test 69 checks, 0 failed (wildcard, attribute, self-closing, an item naming no file).

### Round 4 (independent agent, at 612277713; severities given by the reviewer)

1. **MUST (severity 3)**: files the compiler reads after the guard were not scanned - resource
   headers (`.rh` / `.rh2`: 82 in the plug-ins, e.g. `7zip.cpp` includes `7zip.rh2` after
   `precomp.h`; 6 in the core, e.g. `shexreg.c` includes `versinfo.rh2` after the guard) and vendored
   headers inside plug-in folders (7za 36, exif 4, wtl 5); a `#pragma warning(disable : 4995)` in one
   of them switched the guard off with build and check green (reviewer's compiler proof). **Fixed**:
   the include walk follows every quoted include whatever its extension; vendored files reached (and
   every header under 7za, exif, wtl, ftp/openssl) get the C4995 rule of `src/common/dep`
   (`pragma_only_findings`, push / pop of a vendored header tolerated); the core scan reads
   `src/*.rh`, `src/*.rh2`, `src/lang/*.rh`. Negative control: the pragma appended to `7zip.rh2`,
   `7za/C/7zVersion.h`, `versinfo.rh2` -> 1 finding each, FAILED; restored -> OK. The reviewer's
   comparison of the compile logs' read lists with the scan set (`CL.read.*.tlog`, Debug and Release)
   leaves only the three libssh2 `.c` files of `common/dep`, compiled by SFTP as vendored sources.
2. SHOULD (severity 2): `<ClCompile Update=...>`, `Condition` before `Include`, single quotes, an item
   in a sheet passed unread. **Fixed** fail-closed: `unreadable_items` - any ClCompile item the check
   cannot read is a finding (project and its sheets, core included).
3. SHOULD (severity 2): an opt-out source passed with the guard below its code. **Fixed**:
   `guard_order` - the guard's include comes before the first line of code (the 12 opt-out sources
   do so); through a first local header, that include comes before the code.
4. NOTE (severity 1): `#pragma warning(push)` before the guard and `pop` after it makes C4995 a warning.
   **Fixed**: a guard included inside a warning push is refused (precompiled header and opt-out
   source).
5. NOTE (severity 1): includes the walk does not follow (`.c` / `.cpp`, angle brackets, macros) -
   quoted `.c` / `.cpp` are followed now; angle-bracket and macro includes stay (harmless today:
   the compile-log comparison finds no other unscanned file). **Accepted.**
6. NOTE (severity 1): `-wd4995` not matched. **Fixed** (`[/-]w...`); the guard's `#pragma
   warning(error)` wins over the command line anyway.
7. NOTE (severity 1): `ftp/openssl` headers neither scanned nor vendored - now in the C4995 rule.

Self-test 78 checks, 0 failed (resource header and vendored header after the guard, four unreadable
item forms, guard after the code, guard inside a push, a continued `#define`, `-wd4995`).

### Round 5 (independent agent, at 4ed8fae84) - no MUST, the run closes

Re-run by the reviewer: check OK, self-test 78 / 0 (each round-4 rule switched off in a copy makes it
fail), the compile-log comparisons (`cmp.py`, `reads.py`) 0 differences, saltests 662,211 / 0,
encoding guard 0, no false positive of the new rules on the tree, product code spot-checked without
finding. Findings, all severity 1-2:

1. SHOULD (2): a `ClCompile` item added through a `$(...)` import, a second-level import or a
   `Directory.Build.*` file is never read (proved with a real MSBuild build of a copy).
2. SHOULD (2): a `#pragma warning(push)` in a header before the guard and a `pop` after it in a source
   turn C4995 into a warning (also in the core, 520).
3. NOTE (1): `pch_header` checks only the first `Create` source.

By the maintainer's rule (a round with only severity 1-3 findings: Inbox and close) they went to the
Inbox item `the-plug-in-code-page-call-check-misses-items-of-nested` (source `review:521`). None is
used in the tree today; the compiler's C4995 error stays the primary guard.
