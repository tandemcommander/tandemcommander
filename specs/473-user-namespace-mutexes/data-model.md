# Data model - feature 473

No stored data. Run-time state only.

## User namespace (per process)

| Field | Meaning |
|---|---|
| handle | the open private namespace, kept until the process ends; NULL = unavailable |
| tried | the open was attempted (once per process, thread-safe) |

Names: boundary `TandemCommanderUser` + user SID, alias `TandemCommander`; objects
`TandemCommander\<base>` where `<base>` is `TandemCommanderLoadSaveRegistry` (+ the portable
copy's scope suffix), `TandemCommanderFirstInstance`, `TandemCommanderLegacyCfgSession`.

## Configuration lock - per thread (`CSalCfgLockThread`)

| Field | Meaning |
|---|---|
| Depth | entries of this thread not yet left |
| Owned | this thread owns the kernel mutex (released when Depth returns to 0) |
| Asking | this thread is showing the box |

## Configuration lock - per process

| Field | Meaning |
|---|---|
| Degraded | the user chose Cancel; outermost waits are 1 s and silent until the lock is obtained |

## Transitions (outermost entry, Depth == 0 and not Asking)

```text
wait(Degraded ? 1 s : 20 s)
  acquired / abandoned -> Owned, Depth 1, Degraded = no
  failed               -> not owned, Depth 1
  timeout, Degraded    -> not owned, Depth 1 (silent)
  timeout, unattended  -> wait again
  timeout              -> Asking: box
       Retry  -> wait again
       Cancel -> Degraded = yes, not owned, Depth 1
nested entry (Depth > 0) or entry while Asking -> Depth + 1, no wait
leave: Depth - 1; Depth 0 and Owned -> release, Owned = no; Depth 0 before leave -> error (trace)
```
