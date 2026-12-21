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

- **Decision**: not in this feature; a `decision` item (helper process without `longPathAware`).
- **Rationale**: the limit comes from the process's long-path awareness (the same system code in a
  plain process recycles 2,000-unit paths with `\\?\` in `$I`); the `\\?\` form handed in fails; a new
  shipped program or a `rundll32` entry is installer content (stop-rules §1).

## R6 - COM in the worker thread

- **Decision**: the helper calls `CoInitializeEx(NULL, COINIT_APARTMENTTHREADED)` and balances it when
  it returned S_OK / S_FALSE; with RPC_E_CHANGED_MODE it proceeds in the existing apartment.
- **Rationale**: the worker thread does not initialise COM (`SHFileOperationW` did it internally).

## R7 - Cancel

- **Decision**: an operation result `COPYENGINE_E_USER_CANCELLED` / `HRESULT_FROM_WIN32(ERROR_CANCELLED)`
  or `GetAnyOperationsAborted` TRUE without the program's own veto = the user cancelled: the untouched
  items are "cancelled", not reported; touched items still present with a failure are reported.
