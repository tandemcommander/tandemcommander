# Research - 518

Measurements in `fix-log.md` (*Measurements before*); programs in `probe/`.

## R1 - Which API

- **Decision**: `IFileOperation` with a per-item `IFileOperationProgressSink` (given to `DeleteItem`).
- **Rationale**: `SHFileOperationW` returns 0 / not aborted when it destroyed an item instead of
  recycling it - its result cannot tell the cases apart, and nothing can stop it. The sink sees each
  item (and its subtree) before deletion with a flag saying whether it will be recycled, and an error
  returned there stops the operation before the item.
- **Alternatives**: `SHFileOperationW` + existence check afterwards (reports, but cannot prevent the
  destruction - rejected); pre-computing the limit (the system's limit changes within one process:
  259 fresh, ~290 after a short recycle; a long extension or deep subfolder also matters - rejected).

## R2 - The system's questions

- **Decision**: `FOF_NOCONFIRMATION` on the Recycle Bin route; the program asks.
- **Rationale**: with the system's questions on, a file's "permanently delete?" comes before the sink
  sees it, and after one Yes the system destroys the following items of the operation without asking
  (measured, `s2.txt`). Only with the program asking can "nothing permanently without a question" hold.
  The program's confirmation appears under the same condition as the system's did:
  `SHGetSettings(SSF_NOCONFIRMRECYCLE)` FALSE.
- **Alternatives**: one operation per item with the system's questions (a confirmation per item, and
  each item's own progress window - rejected); `FOF_WANTNUKEWARNING` (the same order problem).

## R3 - Continue after a set-aside item

- **Decision**: after a veto the next operation starts with the item after the vetoed one.
- **Rationale**: an error from the sink ends the operation (the items after it are not touched,
  measured); success codes do not stop the deletion (measured: S_FALSE, COPYENGINE_S_USER_IGNORED,
  COPYENGINE_S_DONT_PROCESS_CHILDREN all destroyed the items). A new operation also clears the system's
  "destroy the rest" state.

## R4 - The shell item limit

- **Decision**: `SAL_SHELLITEM_MAX_UNITS` = the largest length measured to parse (binary search in
  the implementation, fix-log), kept as the constant of the shell-item target.
- **Rationale**: 32,700 units parse, 32,760 fail (E_INVALIDARG) - a path between is refused before the
  operation, named in the report as too long; a parse failure inside the run is reported likewise.

## R5 - Explorer's depth

- **Decision** (review 8): the Recycle Bin operation is created with `CLSCTX_LOCAL_SERVER` - it runs in
  the system's surrogate `dllhost.exe` (`HKLM\Software\Classes\AppID\{3ad05575-8857-4850-9277-11b85bdb8e09}`,
  `DllSurrogate` empty), which is not long-path aware; the program's own process only when that fails.
  First decided "not in this feature, a helper to ship" - review 8 showed that Windows ships the host.
- **Rationale / measurements** (hidden desktop, `oop.cpp` / `bisect.ps1` of the run's scratch, veto sink):
  out of process the limit is **259 units of the path's short (8.3) form**, at any length of the path
  itself (review 9 corrected review 8's reading "30 separators": the bisection's folders of 10 to 255
  letters all had 8-letter short names, so 30 separators was where the short form passed 259 units).
  Sweep with folders of 8 letters (no short names): short form 243 / 252 / 253 recycled, 262 / 271 /
  280 refused; folders of 200 letters: 1,000 units (short 91) and 3,000 units (short 181) recycled.
  The reviewer: a volume that makes no short names (D: here, most data drives) refused 263 units; a
  path within 30 separators with a short form of 333 units refused. In process every path of 280
  units is refused (the 259-unit limit of the path). The veto crosses the
  process boundary (a refused item: `PreDeleteItem` without the recycle flag, vetoed, kept, no UI).
  The surrogate starts on the desktop of the caller (`WinSta0\tc_probe_...` on the hidden desktop, read
  from its PEB; no window on the default desktop) and ends with the caller. The depth the program
  learns from refusals is therefore the units of the short form out of process (GetShortPathNameW;
  the tree walk adds each name's short name), the units of the path in it; a volume is concluded to
  take nothing only from an item whose path itself has at most 259 units (review 9).

## R6 - COM in the worker thread

- **Decision**: the helper calls `CoInitializeEx(NULL, COINIT_APARTMENTTHREADED)` and balances it when
  it returned S_OK / S_FALSE; with RPC_E_CHANGED_MODE it proceeds in the existing apartment.
- **Rationale**: the worker thread does not initialise COM (`SHFileOperationW` did it internally).

## R7 - Cancel

- **Decision**: an operation result `COPYENGINE_E_USER_CANCELLED` / `HRESULT_FROM_WIN32(ERROR_CANCELLED)`
  or `GetAnyOperationsAborted` TRUE without the program's own veto = the user cancelled: the untouched
  items are "cancelled", not reported; touched items still present with a failure are reported.
