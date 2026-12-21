# Research - feature 523

## R1 Starting the sandbox without touching the host

- **Decision**: `wsb start -c <configuration XML>` with Networking, ClipboardRedirection, PrinterRedirection,
  AudioInput, VideoInput disabled and three mapped folders (repository read-only, build read-only, output
  writable); `wsb connect` started through `tools/run_on_hidden_desktop.ps1` to open the user session
  (ExistingLogin) on a hidden desktop; commands through `wsb exec --id <id> -r System|ExistingLogin`; `wsb stop`
  at the end, also after an error.
- **Rationale**: feature 464 measured that `wsb start` + `wsb connect` on a hidden desktop gives a user session
  without a window on the maintainer's desktop; feature 515 opened `WindowsSandbox.exe` with a visible window.
  The suite uses the clipboard (copy names, CF_HDROP): with redirection on, the remote session would copy it to
  the host's clipboard (feature 515 trap: the hidden desktop shares the window station's clipboard).
- **Alternatives**: `.wsb` file + `WindowsSandbox.exe` (visible window; rejected), hidden-desktop probes on the
  host (would change the host's `LongPathsEnabled` and code page; rejected).

## R2 Code page and LongPathsEnabled states

- **Decision**: code page through `HKLM\SYSTEM\CurrentControlSet\Control\Nls\CodePage` (ACP / OEMCP / MACCP: 1250
  / 852 / 10029, or 65001 for all three - what "Beta: Use Unicode UTF-8" writes), then a restart of the sandbox
  (`shutdown /r` inside, then wait until `wsb exec` answers and reconnect). `LongPathsEnabled` through
  `HKLM\SYSTEM\CurrentControlSet\Control\FileSystem`, read by each new process - no restart (feature 515 phase C).
  Each state records `GetACP()`, `GetOEMCP()` and `RtlAreLongPathsEnabled()` measured by the state script.
- **Rationale**: feature 464 trap: GDI A functions decode with the boot's font charset; only a restart gives a
  true state.

## R3 Crash evidence

- **Decision**: a row fails on any of: the process ended before the suite's close; the process did not exit
  within 30 s of the close (killed); exit code other than 0; `IsHungAppWindow` / `WM_NULL` timeout; a top-level
  window of the program matching the fatal pattern (bug report, run-time check, "problem has occurred"); a new
  `TC*.TXT` in `%LOCALAPPDATA%\Tandem Commander`; a new file in the WER LocalDumps folder
  (`HKLM\...\Windows Error Reporting\LocalDumps\tandemcommander.exe`, DumpType 1); an Application-log event
  (providers Application Error 1000, Application Hang 1002, Windows Error Reporting 1001) since the row's start
  whose text names `tandemcommander.exe`. All checked **after** the close.
- **Rationale**: the attached driver collected `r.Crash` but `Classify` ignored it - the 515 heap corruption
  happened while the driver closed the viewer and the program; 0xC0000374 is a fail-fast that reaches WER only.
  The program's own exception handler writes `TC*.TXT` and shows a window instead of a WER event.

## R4 Disk verification and unpaired surrogates

- **Decision**: the manifest stores each relative path as UTF-16 hex (`RelHex`) besides a readable escaped
  form (`RelEsc`, `\uXXXX` for non-ASCII); verification enumerates with `FindFirstFileW` on `\\?\` paths and
  compares UTF-16 units (ordinal, case-sensitive), size and SHA-256, and lists unexpected items (EXTRA).
- **Rationale**: a lone surrogate cannot be encoded in UTF-8; .NET writes U+FFFD and the manifest would never
  match.

## R5 Driving the program

- **Decision**: window messages only (`WM_COMMAND` with the core's command ids from `src/resource.rh2`, posted
  `WM_KEYDOWN` to the panel list `SalamanderItemsBox`, wide `WM_SETTEXT` into dialog fields, `BM_CLICK`), the
  panel location read through Change Directory (command 862, field 210, as `fix_probe_lib.ps1`), names through
  the program's clipboard commands inside the sandbox; the Find results list read cross-process with
  `LVM_GETITEMCOUNT` / `LVM_GETITEMTEXTW` in memory allocated in the program (`VirtualAllocEx`). The program is
  started with `-l <short start> -r <dir> -p 1` and walks down long chains with Home/Down/Enter (`-l` refuses a
  path over `MAX_PATH`, feature 515).
- Command ids (HEAD): copy 727, move 728, delete 729, create dir 730, compare 737, view 742, find 741, rename
  754, clip copy 773, pack 850, unpack 851, select all 842, change dir 862, copy full name 709, copy name 710,
  copy full path 711, exit 734 (`src/resource.rh2`).

## R6 Negative controls

- **Decision**: (1) the 0.6.1 portable ZIP (`build/tandemcommander-0.6.1-x64-portable.zip`, carries the crash
  fixed by 515) unpacked into the output folder's `nc` subfolder and run with `-Tests view` in one state: the
  32,000 / long-line view row must FAIL naming the crash; (2) the suite's verification against a manifest with
  one added item: the row must FAIL with MISSING; (3) a KNOWN entry must not hide a crash.

## R7 Not in scope

- The attachment's configuration, startup-time, 20,000-file, external editor, shortcut, fcremote, Save dialog
  and paste groups (spec Clarifications). Adding the run to `backlog/RELEASE.md` (decision item).
