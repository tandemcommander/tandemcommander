# Data model - 508

## CGcTabRepo (src/plugins/gitclient/gcframe.h) - one new field

| Field | Type | Meaning |
|---|---|---|
| `HistoryWanted` | `bool`, false | a finished read asked for the history (asked by its caller, or the references changed, or a first read) while the tab was not shown; cleared by `LoadHistory` |

Existing fields read by the rules: `Loaded` (the first read arrived), `Stale` (changed while
inactive), `GraphMode` (`sggmFiltered` = the list was loaded with a history filter).

## State transitions

```text
read ends, tab shown,  need -> LoadHistory (HistoryWanted = false)
read ends, tab hidden, need -> HistoryWanted = true
ActivateTab:  !Loaded                    -> Refresh(history)
              Stale, wanted or filtered  -> Refresh(history)
              Stale                      -> Refresh(no history)
              wanted or filtered         -> LoadHistory
              otherwise                  -> nothing read (focus restored as before)
need = asked || refsChanged || HistoryWanted
```
