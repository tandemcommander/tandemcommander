# Data model

## CSalZoneRun (one unpack)

| Field | Meaning |
|---|---|
| Archive | exact path; its mark is read in *Prepare* |
| TempFolder | our folder `PACK*.tmp` in the target, always there |
| UsesTemp | the program unpacks into it: its files get the mark before they are moved |
| Target | the folder a command of the user writes to; empty for the program's own commands |
| Mark | empty: nothing is watched or marked |
| TargetReal, TargetID | where the target is and its number before the run |
| From | change time of the temporary folder |
| Unfinished | the target was not finished: after *Cancel* the user gets the message |

## CSalZoneWatch (the target during the run)

| Field | Meaning |
|---|---|
| Files | names below the target written to or arrived |
| Folders | names of folders arrived or renamed: searched by time |
| Left | numbers of files taken out of the target that nobody had written to |
| Wrote | numbers of files written in the target |
| Moved | something at or above the target was renamed, removed or made |
| Where | names the original target can have now |
| Lost | the changes are not all known: the target is searched by time |

## Orders of the run's thread

`prepare` -> `finish` (with or without the temporary folder) -> `remove` -> `end`; taken together they are done in this order.
