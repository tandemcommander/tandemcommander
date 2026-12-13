# Research - feature 473

## R1 Can another account create the namespace first?

- Decision: a private namespace with the boundary `TandemCommanderUser` + the user's SID.
- Rationale: measured at cae5f3ca (probe row NSFOREIGN, and a scratch check before it):
  `CreatePrivateNamespaceW` with a boundary holding another user's SID (`S-1-5-21-1-2-3-1001`) or
  LocalService (`S-1-5-19`) fails with `ERROR_ACCESS_DENIED` (5); with the caller's own SID it
  succeeds. The kernel requires the boundary SIDs in the caller's token, so the namespace of user
  A can only be created by A's processes (or by a process holding A's token - SYSTEM, which can do
  anything anyway).
- Alternatives considered: keep the global names and check the owner after opening (item's second
  option). Rejected: a squatted name still leaves the program without a lock (it cannot use the
  other user's object), reading the owner needs `READ_CONTROL` the squatter can deny, and an
  elevated copy's objects are owned by Administrators - the check would need exceptions.

## R2 Is the namespace shared by all sessions?

- Decision: yes, assumed - private namespaces are looked up by boundary and alias in a table of the
  (server) silo, not in a session's `BaseNamedObjects`; this is why the boundary is what isolates
  them. Two sessions of one user (console + RDP, RDS with several sessions per user) then share the
  lock and the first-instance mark as the old `Global\` names did.
- Not drivable here (one session); a release-checklist line asks a person to confirm it on an RDS
  host (two sessions of one user: the second copy shows no TEMP question while the first runs).

## R3 Lifetime

- Decision: every process opens the namespace once (first use) and keeps the handle until it ends;
  the namespace is never closed with `PRIVATE_NAMESPACE_FLAG_DESTROY`.
- Rationale: a namespace lives while a handle to it is open; the objects inside are reached through
  it. Keeping it open avoids a later `CreateMutex` / `OpenMutex` failing because another copy just
  closed the last handle.

## R4 Create / open race

- Decision: `CreatePrivateNamespaceW`; on `ERROR_ALREADY_EXISTS` `OpenPrivateNamespaceW`; when the
  open finds nothing (`ERROR_PATH_NOT_FOUND` / `ERROR_FILE_NOT_FOUND`: the last other copy ended in
  between) try again, at most 5 rounds; any other error = unavailable (fallback, FR-007).

## R5 Elevated and normal copies

- Decision: the namespace and object descriptors are `D:P(A;;GA;;;<user SID>)(A;;GA;;;SY)` - the
  user's SID is in both an elevated and a filtered token; a group (Administrators) would be
  deny-only in the normal token. No explicit integrity label is set: objects created by a process
  at or above medium integrity get no label and count as medium, which is what the old Everyone
  descriptor already relied on for elevated + normal copies.
- Not drivable here (the run is not elevated): a release-checklist line.

## R6 The bounded wait

- Decision: 20 s for the outermost entry of a thread, then a Retry / Cancel box shown by the waiting
  thread (`MessageBoxW`, no owner, `MB_TASKMODAL | MB_TOPMOST | MB_SETFOREGROUND`, default Retry).
  Cancel = continue without the lock and mark the process "degraded": later outermost waits are 1 s
  and silent; obtaining the lock ends the degraded state. Unattended close: no box, wait again.
- Rationale: with the namespace only the user's own copies can hold the lock; normal holds are short
  (a configuration save). 20 s is far above them and short enough to explain a hang. Retry as the
  default keeps the old meaning (wait); continuing is the user's explicit choice and the box names
  its risk. Without the degraded state a start that continued would ask again at each of its ~10
  configuration reads.
- `SalMessageBox` is not used: it does not implement `MB_TASKMODAL` (`msgbox.cpp`) and is not
  usable before the language module; `regwork.cpp` uses `MessageBoxW` for the same reason.
- Reentrancy: a box pumps messages; an entry on the same thread while it asks proceeds without
  waiting and without a second box (FR-005).

## R7 Fallback

- Decision (spec Clarifications): namespace unavailable -> `Local\<name>` with the user-only
  descriptor for the lock and the legacy mark; the first-instance mark reports "not first" (the
  TEMP clean-up question is skipped - it could delete files of a copy in another session).

## R8 Older versions running at the same time

- An older copy in another session keeps using `Global\...`; the new copy does not take those names
  (that would re-open the hang). Both still run; they do not lock each other out of the
  configuration until the old copy ends. Named in the changelog entry.
