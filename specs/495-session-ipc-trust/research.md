# Research: 495 session IPC trust

## R1 - Where the names live

- Decision: the session namespace (default for a process: `Local`) with `_<SID>_<RID hex>`.
- Rationale: the process list is per session by design ("only one instance" must hand the start to
  a copy the user sees). The 473 user namespace spans sessions.
- Alternatives: 473 namespace + level suffix (rejected: crosses sessions); a new private namespace
  per session (more code, the same squat question inside it).

## R2 - Squatting inside the session

- Decision: an existing object is trusted only when owner ∈ {token user, token default owner} and
  its mandatory label RID ≥ the copy's RID (no label = Medium). Read with `GetSecurityInfo
  (OWNER | LABEL)` on the handle `Create*W` returned (it holds READ_CONTROL).
- Rationale: a process cannot give an object a label above its own level without
  SeRelabelPrivilege, and cannot make another account the owner without SeRestore/SeTakeOwnership;
  so a Medium squatter of an elevated copy's names, or another account's squatter, is detected.
  Measured stand-in: a Medium process may label its object Low (row SQUATLOW).
- Alternatives: names only (squattable), the 473 namespace (cross-session, see R1).

## R3 - Label mask

- Decision: `NWNRNX` (no write, read, execute up).
- Rationale: SYNCHRONIZE (holding / waiting on a mutex) is in the execute mapping of mutants and
  events; the map holds panel paths.

## R4 - The count and the view

- Decision: read once, clamp to `MAX_TL_ITEMS`; `VirtualQuery(view).RegionSize ≥ sizeof(struct)`.
- Measured at ab6b8830: 0xFFFFFFFF → crash at the next start (Items[-1]); 600 → Tasks dialog crash;
  a 4 KB section with 200 items → start crash.

## R5 - The copy-hook objects

- Decision: created in `InitSalShLib`, which runs after the registration block and only when
  `SalShExtRegistered`; the paste event's owner stays `CTaskList` (closed after the control thread
  ends); the control thread waits on a process-local re-arm event and rebuilds its wait set.
- Rationale: measured: with no shell extension the three objects existed and a held mutex hung
  the start; a forged paste froze the main window.

## R6 - The settings import

- Decision: list says another entry, or list unavailable / busy → TRUE; else a Toolhelp snapshot:
  another PID in this session whose `QueryFullProcessImageNameW` path equals ours
  (`SalPathEqualOrdinalCI`); open or query failure for a process of the same file name counts.
- Rationale: the list no longer covers other accounts and levels of the session; the import's rule
  is fail closed.

## R7 - Shell extension and salbreak

- Decision: both build the same name from their own token (`SalIpcScopedNameW`). The shell
  extension reaches only copies of Explorer's account and level (an elevated copy's copy hook is
  out of Explorer's reach - intended). salbreak is a developer tool with its own solution: source
  updated, build attempted.
