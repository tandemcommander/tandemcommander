# Contract: session IPC objects (feature 495)

Parties: copies of Tandem Commander of one session, the Explorer copy hook (`salext*.dll`, not
shipped), the developer tool `tools/salbreak`.

## Names

`SalIpcScopedNameW(buf, size, base, sid, rid)` = `<base>_<sid>_<rid as %X>`; `base` is the name of
up to 0.6.0 with the portable scope of feature 428 (installed edition: unchanged). FALSE when a
part is empty, holds a byte outside printable ASCII or a backslash, or the result does not fit (a
name is never cut).

| Object | base |
|---|---|
| process list memory | `TandemCommander01ProcessList` |
| its mutex | `TandemCommander01ProcessListMutex` |
| command event | `TandemCommander01ProcessListEvent` |
| done event | `TandemCommander01ProcessListEventProcessed` |
| copy-hook mutex | `TCExten_SharedMemMutex1` |
| copy-hook memory | `TCExten_SharedMem1` |
| paste event | `TCExten_DoPasteEvent1` |

## Descriptor

`D:P(A;;GA;;;<sid>)(A;;GA;;;SY)S:(ML;;NWNRNX;;;S-1-16-<rid decimal>)`.

## Trust and bounds

- A found object: owner is the token user or token default owner, and label RID ≥ own RID (no
  label counts as 0x2000). Otherwise not used.
- Views: region size ≥ the structure. Count: `min(count, 500)`, read once.
- Copy-hook mutex: waits ≤ 5000 ms; timeout = the step is skipped.

## Compatibility

Layouts unchanged. Copies of 0.6.0 and older (old names) and this version do not see each other.
