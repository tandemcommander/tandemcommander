# Research - 498 filter-long-off

## R1 - Which limit replaces MAX_PATH in Change Filter

- Decision: `MAX_GROUPMASK` (1001 bytes with the terminating zero) for the byte check
  (`DlgItemTextFitsU8`), the check group's `EditLine`, the `SalGetWindowTextU8` read in `Transfer`;
  `MAX_GROUPMASK - 1` characters for `CB_LIMITTEXT`.
- Rationale: it is the capacity of `CMaskGroup::MasksString` (masks.h), of a tab record
  (`SAL_TAB_FILTER_MAX`, static_assert in paneltabs.h) and of `GetFilterFromPanel` for plug-ins.
  The current panel filter always fits, so the refusal never hits it (item *Expected*).
- Alternatives: keep `MAX_PATH` and skip the check for "Do not use filter" - rejected: `Transfer`
  stores the field in the group and the history in both modes (270's reason for the check), and
  "Use filter" with the text unchanged would still be refused.

## R2 - Consumers of a longer filter (enumerated with Grep at a86506e6)

| Site | Takes > 259 bytes? | Action |
|---|---|---|
| `CFilterDialog::Transfer` -> `AddValueToStdHistoryValues` (salamdr6.cpp) | yes (malloc by strlen) | none |
| `SaveHistory` / `LoadHistory` (salamdr2.cpp) | yes (strlen + 1 / GetSize) | none |
| `LoadComboFromStdHistoryValues` -> `SalComboAddStringU8` | yes (SalU8ToWAlloc) | none |
| `SaveConfig` `SetValue(actKey, PANEL_FILTER, ..., -1)` (mainwnd2.cpp) | yes | none |
| load `GetValue(actKey, PANEL_FILTER, REG_SZ, filter, MAX_PATH)` (mainwnd2.cpp) | **no**: ERROR_MORE_DATA -> "Error Loading Configuration (234)" box, filter lost (measured) | buffer `MAX_GROUPMASK` |
| the same function's `ConfigVersion < 22` conversion (`strcpy`/`strcat` of a history entry) | unbounded `strcat` into the buffer (old configurations only) | bounded: used only when it fits |
| tab records `GetValue(..., SAL_TAB_FILTER_MAX)`, `paneltabs.cpp` copies | yes (1001) | none |
| `DirectoryLineSetText` (fileswn1.cpp) | **no**: `lstrcpyn(..., MAX_PATH)`, buffer `pathLen + MAX_PATH + 4` - shown cut, possibly inside a UTF-8 character | buffer sized by the filter's length, copied whole |
| tooltip in fileswnt.cpp (`r += Filter.GetMasksString()`) | yes (std::string) | none |
| `GetFilterFromPanel` (zip.cpp) | yes (checks against the caller's size) | none |

## R3 - A stored value over the capacity

- Decision: unchanged - `GetValue` fails as before (the box of a read error is the existing
  behaviour for a value the program never writes); nothing is cut.
- Rationale: the program never writes more than 1000 bytes (the group's `SetMasksString` limits
  it); only a hand-edited registry reaches it. Conservative (stop-rules §1 step 4).
