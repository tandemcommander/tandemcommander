# Data model - 518

## Delete item (`CShellDeleteItem`, state enum in `src/common/salshdelete.h`)

| Field | Meaning |
|---|---|
| PathU8 | the full path (UTF-8 / WTF-8), heap, never cut |
| State | see below |
| Error | the system's HRESULT for a failure (0 = none known) |

States:

| State | Set when | Reported |
|---|---|---|
| Pending | added, not yet in an operation, or after a set-aside item of the same operation | - |
| Done | gone after the operation | no |
| SetAside | the system would not recycle it; the sink stopped the operation before it | in the question |
| TooLong | over the shell item limit (never handed to the system) | yes (too long) |
| Failed | still present after an operation that touched it, or the system could not take it (parse error) | yes, with Error |
| Cancelled | not reached because the user cancelled | no |
| Declined | SetAside and the user answered No | no |

Transitions after one operation (pure function `SalShDelAfterOperation`): input per item = was it in
the operation, did its sink see a Pre, did its sink veto, its first failure HRESULT, does it still
exist; per operation = vetoed index, user cancelled. Output = new state; the next start index.
