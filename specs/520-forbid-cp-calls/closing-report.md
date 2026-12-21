# Closing report - 520-forbid-cp-calls
Backlog item: forbid-code-page-windows-file-calls-in-the-core - The compiler refuses code-page Windows file calls in the core
Outcome: closed

## What changed

- `src/common/salnocpcalls.h` (new, included last by `src/precomp.h`): 188 code-page Windows
  functions that take or return a path, file name, command line or module name are
  `#pragma deprecated`, and C4995 is an error - a new code-page call in the core does not compile,
  in Debug / Release, installed / portable. The only exceptions are marked on the line before the
  call: `#pragma warning(suppress : 4995) // code-page call: <reason; backlog item>` (54 marks).
- All 188 sites of the Debug build were treated: exact wide equivalents for ASCII literals and
  system folders; new UTF-8 services in `src/common/salfileio.*` (`SalGetDriveTypeU8`,
  `SalGetSystemDirectoryU8`, `SalGetWindowsDirectoryU8`, `SalGetDiskFreeSpaceExU8`,
  `SalGetDiskFreeSpaceU8`, `SalGetVolumeInformationU8`, `SalWNetGetConnectionU8`,
  `SalGetPathFromIDListU8`, `SalEnumNetDisksU8`); code-page fallbacks that ran a code-page call with
  UTF-8 bytes removed (refuse instead); the network dialogs and enumerations, device opens, icon
  extraction (`ExtractIconsW`), help (`HtmlHelpW`) and `file://` addresses (`salfileurl.h`) converted.
- `tools/check_cp_calls.py` (new): runs at every `build.cmd`; `--list` shows every exception with its
  reason, `--self-test` (45 checks), `--negative-control` (run by `build.cmd full`).
- `tools/check_encoding.py`: the draft rule `ansi-api-on-utf8-path` removed (the compiler replaces it).
- Docs: `CLAUDE.md` standing rule (520), `architecture/08-code-standards.md` section.

## Measurements (before / after, commands)

- Before (HEAD0 caf7533e8): no guard; a trial header force-included in the 152 core sources found 160
  distinct sites, the real Debug build with the header at warning level 1 found 188.
- After: `build.cmd`, `build.cmd portable`, `build.cmd release`, Release portable core (MSBuild,
  `TcEdition=portable`) - `BUILD SUCCEEDED` with C4995 an error; `check_cp_calls.py --negative-control`
  in all four configurations: an added `CreateFile` and `::GetDriveTypeA` fail with C4995, a marked
  one compiles. Review 3 added a real control: `DeleteFile(p)` appended to `fileswn3.cpp` in a clean
  worktree failed the build with `error C4995: 'DeleteFileA'`.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` - `TOTAL: 0 finding(s)`.
- `python tools/check_cp_calls.py` - `OK (188 names listed, 54 marked exception(s))`; self-test 45/0.
- `build.cmd full` (Debug, before the review fixes) - `BUILD SUCCEEDED`, negative control OK; Debug,
  Release, both portable builds after every review round - succeeded, negative controls OK.
- `saltests` - `662201 checks, 0 failed` (`TestWrappers520`, `TestFileUrl520`).
- GUI probe `probe/cp520_probe.ps1` (hidden desktop, ACP 1250): before 13 PASS / 3 FAIL (URL-LONG,
  URL-PCT8, URL-PCT1) / 1 NOT DRIVEN; after 16 PASS / 0 FAIL / 1 NOT DRIVEN (NET-INTL); registry
  restored and identical each run.

## Reviews (findings and what was done)

- Second opinion (codex, read-only; agy at its limit): 11 findings - startup crash when the program
  path does not fit `MAX_PATH` as UTF-8 (fixed), viewed-file code-page delete after any
  `ERROR_INVALID_NAME` (fixed), Connect dialog with a cut UNC root (fixed), enumeration memory error
  (fixed), NULL roots (fixed), seven ways around the check (fixed), unlisted functions (listed);
  `EnumInstalledModules` empty name and the content of reasons recorded.
- Review 1: 4 MUST (file:// %-escaped UTF-8, `HtmlHelpA`, `EnumInstalledModules` encoding for older
  plug-ins, the startup crash) and 4 SHOULD - all fixed.
- Review 2: 1 MUST (`SHDefExtractIconA` unlisted, icons lost outside the code page) and 3 SHOULD - all
  fixed, plus three NOTEs.
- Review 3: no MUST; severity 1-3 findings went to the Inbox (maintainer's rule).

## Owed to a person (the lines added to the release checklist)

- `manual-checks-owed-before-the-next-release`: "Network drives named outside the code page
  (feature 520)" - mapped drive label, Disconnect (F12), Connect Network Drive (F11), Drive
  Information, and overlay badges whose icon file lies under a folder named outside the code page.
- The CHANGELOG entry below: the tree has no `[Unreleased]` section, so it is for the maintainer to
  add.

## CHANGELOG entry (no `[Unreleased]` section in the tree - for the maintainer to add)

- **Some places named another file or failed for names with accented or Chinese letters, or long
  paths** (feature 520): the drive bar and the Disconnect / Connect dialogs with network drives
  named outside the system code page, Drive Information and free space of such folders, icons of
  overlay handlers installed under such a folder, plug-in help under such an install folder, and
  `file://` addresses with %-escaped letters (as a browser copies them) or longer than 260
  characters. They now use the wide Windows calls, and a code-page Windows file call in the program
  no longer compiles: each one that must stay for older plug-ins is listed with its reason. Limits:
  older plug-ins that hand code-page text to the program's services keep the old behaviour.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The Disconnect dialog showed code-page share names through the UTF-8 list and could not
  disconnect a share named outside the code page (3).
- `GetNetworkDrivesBody` cut a remote path at `MAX_PATH - 1` bytes (2).
- `IsNetworkProviderDrive` compared a UTF-8 UNC path with the code-page remote name (2).
- `EnumInstalledModules` could write past the plug-in's `MAX_PATH` buffer (3).
- The `salopen.exe` launch failed under an install folder outside the code page (3).
- The `=X:` current-directory variable stored a code-page reading of a UTF-8 path (2).
- The default panel path indexed `DefaultDir` by an empty system folder if that read failed (1).

## New Inbox items (slug - title)

- `the-code-page-call-guard-of-the-core-has-small-gaps-left-by` - The code-page call guard of the
  core has small gaps left by review 3
