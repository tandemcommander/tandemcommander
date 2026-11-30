# Research - 434 A device folder that cannot be listed no longer hangs the program

## R1 Where the loop is

- Decision: fix the plug-in framework's `ChangePath` (`src/plugins/portables/fxfs.cpp`), not the core.
- Rationale: the core loop `CFilesWindow::ChangeAndListPathOnFS` (`src/fileswn2.cpp`) is correct by the
  plug-in contract (`spl_fs.h`, `ChangePath`: "shortens the path ... when the path cannot be listed
  (ListCurrentPath returns FALSE for it)"); it is shared by every file-system plug-in (FTP, WebDAV,
  ...), which already honour the contract. `CFxPluginFSInterface::ChangePath` only walks the parents
  (`GetEnumeratorForPath` enumerates each parent until it finds the next component) and never
  enumerates the folder itself, so it cannot know that the folder fails; only `ListCurrentPath` does.
- Alternatives: (a) a core guard that breaks the loop when `ChangePath` returns the same path - changes
  behaviour for every plug-in and would be a core decision on plug-in semantics; rejected. (b) let
  `ChangePath` enumerate the whole folder to validate it - doubles the device traffic of every path
  change (a phone folder can hold thousands of objects); rejected. (c) let `ListCurrentPath` skip the
  object and show the rest - contradicts *Expected* ("not shown as if it were"); rejected.

## R2 The record and its lifetime

- Decision: `ListCurrentPath` that fails during the enumeration stores a copy of the current path and the
  HRESULT; the next `ChangePath` takes the record (clears it) before doing anything; a successful
  listing clears it too.
- Rationale: the core calls `GetCurrentPath` then `ChangePath` right after a failed `ListCurrentPath`
  (the only core caller, `fileswn2.cpp`; `plugins1.cpp` is the wrapper). Consuming the record on any
  `ChangePath` keeps a stale record from shortening a later visit after the device recovered (FR-005).

## R3 Where to go and what to say

- Decision: one level up (`CFxPath::CutLastComponent`), the error box via the existing
  `ShowChangePathError(path, hr)` naming the failed folder; at a path with no component to cut,
  `ChangePath` returns FALSE (contract: "returns FALSE only when no path is accessible on this FS").
- Rationale: the core repeats the loop, so a failing parent is shortened again; the passes are bounded
  by the path depth. The message is shown in every mode (mode 1 silences only a path that no longer
  exists).

## R4 The pure rule

- Decision: `SalWpdAfterFailedListing(BOOL haveRecord, BOOL samePath, BOOL canCut)` ->
  `SALWPD_LIST_CHANGE_AS_ASKED` / `SALWPD_LIST_SHORTEN` / `SALWPD_LIST_NONE_ACCESSIBLE` in
  `src/common/salwpdrules.h` (header-only, already shared by the plug-in and saltests, feature 433).

## R5 The measurement and the probe

- Measured at `371826ed`: `wpd433_probe.ps1 -Portable -Only LIST-FAIL` on the Debug portable build ->
  `LIST-FAIL END FAIL ... WM_NULL False` (hang).
- Finding on the way (severity 4, probe tooling): `-Portable` given with the normal Debug tree runs a
  non-portable copy, which reads and writes the installed edition's key `HKCU\Software\Tandem Commander`
  (measured in this run: the key's hash changed, panel paths became `%TEMP%\tc433\first`). Fix: the
  probe refuses `-Portable` unless the program's folder is a `*_portable` build tree.
