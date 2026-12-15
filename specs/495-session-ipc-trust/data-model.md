# Data model: 495 session IPC trust

No persistent data. The shared structures keep their layout (`src/tasklist.h`, `src/shexreg.h`).

## Object class

| Field | Value |
|---|---|
| name | `<base><portable scope>_<user SID>_<integrity RID, uppercase hex>` |
| DACL | user SID: GENERIC_ALL; SYSTEM: GENERIC_ALL; nobody else |
| label | the creator's RID, policy no-write-up, no-read-up, no-execute-up |
| trusted when found existing | owner = token user or token default owner, label RID ≥ own RID |

## Process list (`CProcessList`, 29 876 bytes)

- `ItemsCount`: read once per use, bounded to 500.
- Command: `Todo`, `TodoUID`, `TodoTimestamp`, `PID`, `CommandLineParams` - carried out from a local
  copy; `LeftPath`, `RightPath`, `ActivePath`, `TitlePrefix` get a zero in their last byte.

## Copy-hook memory (`CSalShExtSharedMem`)

- Exists only when the shell extension is registered; view checked to hold the structure.
