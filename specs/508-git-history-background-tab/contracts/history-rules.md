# Contract - 508 history rules (src/common/salgitpage.h, header only)

## SalGitHistoryOnRead(asked, refsChanged, wanted, shown) -> CSalGitHistoryOnRead

What a finished read of a tab does with its history.

| asked or refsChanged or wanted | shown | result |
|---|---|---|
| false | any | `sghrNone` (nothing) |
| true | true | `sghrLoad` (load now) |
| true | false | `sghrKeep` (keep it wanted for the activation) |

## SalGitActivateHistory(loaded, stale, wanted, filteredList) -> CSalGitActivateHistory

What activating a tab reads. `want = wanted || filteredList` (the activation clears the history
filters: a list loaded with one is not the tab's history).

| loaded | stale | want | result |
|---|---|---|---|
| false | any | any | `sgahReadWithHistory` |
| true | true | true | `sgahReadWithHistory` |
| true | true | false | `sgahRead` (as before 508) |
| true | false | true | `sgahLoad` |
| true | false | false | `sgahNone` (as before 508) |

Callers: `CGcFrame::Refresh`'s completion and `CGcFrame::ActivateTab` (gcframe.cpp). saltests:
`src/saltests/git508_tests.inc` (every row, and the pre-508 rules as the negative control).
